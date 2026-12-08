// Persistence of system 06 (S7): character_spell, character_talent and
// character_aura (server/sql/characters/06_001_spells.sql), through a
// CharacterPart: read on the DB worker, applied on the world thread.
#include "game/systems/s06_spells/spells.hpp"

#include "game/world.hpp"

#include <algorithm>

namespace tf::spells {

namespace {

struct SavedAura {
    std::uint32_t spell_id = 0;
    std::uint64_t caster = 0;
    std::uint8_t stacks = 1;
    std::uint32_t remaining_ms = 0;
    std::array<std::int32_t, kMaxEffects> amounts{};
};

struct SavedCharacter {
    std::vector<std::pair<std::uint32_t, LearnSource>> spells;
    std::vector<std::pair<std::uint8_t, std::uint8_t>> talents;  // row, column
    std::vector<SavedAura> auras;
};

}  // namespace

void Spells::register_character_part() {
    CharacterPart part;
    part.name = "s06_spells";

    part.load = [this](db::Database& db, ObjectGuid guid) -> CharacterPart::Apply {
        SavedCharacter saved;
        const auto id = static_cast<std::int64_t>(guid.counter());
        auto spells = db.prepare("SELECT spell_id, source FROM character_spell WHERE character_guid = ?1");
        spells.bind(1, id);
        while (spells.step()) {
            saved.spells.emplace_back(static_cast<std::uint32_t>(spells.column_int(0)),
                                      parse_learn_source(spells.column_text(1)).value_or(LearnSource::gm));
        }
        auto talents = db.prepare("SELECT talent_row, talent_column FROM character_talent WHERE character_guid = ?1");
        talents.bind(1, id);
        while (talents.step())
            saved.talents.emplace_back(static_cast<std::uint8_t>(talents.column_int(0)), static_cast<std::uint8_t>(talents.column_int(1)));
        auto auras = db.prepare(
            "SELECT spell_id, caster_guid, stacks, remaining_ms, amount0, amount1, amount2 FROM character_aura WHERE character_guid = ?1");
        auras.bind(1, id);
        while (auras.step()) {
            SavedAura a;
            a.spell_id = static_cast<std::uint32_t>(auras.column_int(0));
            a.caster = static_cast<std::uint64_t>(auras.column_int(1));
            a.stacks = static_cast<std::uint8_t>(auras.column_int(2));
            a.remaining_ms = static_cast<std::uint32_t>(auras.column_int(3));
            for (std::size_t i = 0; i < kMaxEffects; ++i) a.amounts[i] = static_cast<std::int32_t>(auras.column_int(4 + static_cast<int>(i)));
            saved.auras.push_back(a);
        }

        // On the world thread, once the Player exists.
        return [this, saved = std::move(saved)](Player& player) {
            auto& knowledge = player.get_or_add<SpellKnowledge>();
            for (const auto& [spell_id, source] : saved.spells) {
                if (book_.find(spell_id)) knowledge.known.emplace(spell_id, source);  // spells removed from the data are dropped
            }
            for (const auto& [row, column] : saved.talents) {
                if (row < kTalentRows && book_.talent(player.class_id, row, column)) knowledge.talents[row] = static_cast<std::int8_t>(column);
            }
            // Decision 10: auras paused while offline, same time left as when saved.
            auto& state = player.get_or_add<AuraState>();
            const auto now = world_.now_ms();
            for (const auto& s : saved.auras) {
                const SpellTemplate* spell = book_.find(s.spell_id);
                if (!spell || state.auras.size() >= kMaxAuras) continue;
                Aura aura;
                aura.spell = spell;
                aura.caster = ObjectGuid{s.caster};
                aura.stacks = std::max<std::uint8_t>(1, s.stacks);
                aura.duration_ms = spell->duration_ms;
                aura.applied_at = now;
                aura.expires_at = now + s.remaining_ms;
                aura.amounts = s.amounts;
                aura.charges = spell->proc_charges;
                for (std::size_t i = 0; i < spell->effects.size(); ++i) {
                    if (spell->effects[i].period_ms) aura.next_tick[i] = now + spell->effects[i].period_ms;
                }
                std::array<bool, kMaxAuras> used{};
                for (const auto& a : state.auras) used[a.slot] = true;
                while (used[aura.slot]) ++aura.slot;
                state.auras.push_back(aura);
                active_.insert(player.guid());
            }
        };
    };

    part.snapshot = [this](const Player& player) -> CharacterPart::Write {
        SavedCharacter saved;
        if (const auto* knowledge = player.get<SpellKnowledge>()) {
            for (const auto& entry : knowledge->known) saved.spells.push_back(entry);
            for (std::size_t row = 0; row < kTalentRows; ++row) {
                if (knowledge->talents[row] >= 0) saved.talents.emplace_back(static_cast<std::uint8_t>(row), static_cast<std::uint8_t>(knowledge->talents[row]));
            }
        }
        // R19: only auras with more than 30 s left, not controls, not passives
        // (those come back from the known spells) and not endless.
        const auto now = world_.now_ms();
        if (const auto* state = player.get<AuraState>()) {
            for (const auto& a : state->auras) {
                if (a.expires_at == 0 || a.spell->has(attr_passive)) continue;
                const bool control = std::any_of(a.spell->effects.begin(), a.spell->effects.end(),
                                                 [](const SpellEffect& e) { return is_control_aura(e.aura); });
                if (control || a.expires_at <= now + settings_.save_aura_min_remaining_ms) continue;
                saved.auras.push_back({a.spell->spell_id, a.caster.raw, a.stacks, static_cast<std::uint32_t>(a.expires_at - now), a.amounts});
            }
        }
        const auto id = static_cast<std::int64_t>(player.guid().counter());
        return [saved = std::move(saved), id](db::Database& db) {
            const auto now = db::unix_now();
            for (const char* table : {"character_spell", "character_talent", "character_aura"}) {
                db.prepare(std::string("DELETE FROM ") + table + " WHERE character_guid = ?1").bind(1, id).run();
            }
            for (const auto& [spell_id, source] : saved.spells) {
                db.prepare("INSERT INTO character_spell (character_guid, spell_id, source, learned_at) VALUES (?1, ?2, ?3, ?4)")
                    .bind(1, id).bind(2, spell_id).bind(3, learn_source_name(source)).bind(4, now).run();
            }
            for (const auto& [row, column] : saved.talents) {
                db.prepare("INSERT INTO character_talent (character_guid, talent_row, talent_column, chosen_at) VALUES (?1, ?2, ?3, ?4)")
                    .bind(1, id).bind(2, static_cast<int>(row)).bind(3, static_cast<int>(column)).bind(4, now).run();
            }
            for (const auto& a : saved.auras) {
                db.prepare(
                      "INSERT OR REPLACE INTO character_aura (character_guid, caster_guid, spell_id, stacks, remaining_ms, amount0, amount1, amount2, applied_at)"
                      " VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9)")
                    .bind(1, id).bind(2, static_cast<std::int64_t>(a.caster)).bind(3, a.spell_id).bind(4, static_cast<int>(a.stacks))
                    .bind(5, a.remaining_ms).bind(6, a.amounts[0]).bind(7, a.amounts[1]).bind(8, a.amounts[2]).bind(9, now).run();
            }
        };
    };

    part.erase = [](db::Database& db, ObjectGuid guid) {
        for (const char* table : {"character_spell", "character_talent", "character_aura"}) {
            db.prepare(std::string("DELETE FROM ") + table + " WHERE character_guid = ?1").bind(1, static_cast<std::int64_t>(guid.counter())).run();
        }
    };

    world_.characters().add_part(std::move(part));
}

}  // namespace tf::spells
