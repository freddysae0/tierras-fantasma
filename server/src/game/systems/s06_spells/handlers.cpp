// Opcodes and events of system 06: casting from the client, the class trainer,
// talents, the spellbook packets and what other systems' events mean for spells.
#include "game/systems/s06_spells/spells.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s11_money.hpp"
#include "game/core/contracts/s17_zones.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <cmath>

namespace tf::spells {

namespace {

constexpr float kMovedEpsilon = 0.01f;  // tiles: less than this is not "moving"

std::uint8_t talent_row_level(std::size_t row) { return static_cast<std::uint8_t>(10 * (row + 1)); }  // 10, 20 ... 60

}  // namespace

// ------------------------------------------------------- knowledge ---

bool Spells::knows_spell(const Player& player, std::uint32_t spell_id) const { return knows_or_talent(player, spell_id); }

void Spells::learn_spell(Player& player, std::uint32_t spell_id) { learn(player, spell_id, LearnSource::gm, true); }

bool Spells::learn(Player& player, std::uint32_t spell_id, LearnSource source, bool notify) {
    const SpellTemplate* spell = book_.find(spell_id);
    if (!spell) return false;
    auto& knowledge = player.get_or_add<SpellKnowledge>();
    if (!knowledge.known.emplace(spell_id, source).second) return false;
    if (spell->has(attr_passive)) execute(player, *spell, &player, player.position, 0, true);
    if (notify) send_spellbook(player);
    return true;
}

void Spells::apply_passives(Player& player) {
    auto apply = [&](std::uint32_t spell_id) {
        const SpellTemplate* spell = book_.find(spell_id);
        if (spell && spell->has(attr_passive) && !has_aura(player, spell_id)) execute(player, *spell, &player, player.position, 0, true);
    };
    if (const auto* knowledge = player.get<SpellKnowledge>()) {
        for (const auto& [id, source] : knowledge->known) apply(id);
        for (std::size_t row = 0; row < kTalentRows; ++row) {
            if (knowledge->talents[row] < 0) continue;
            if (const auto* t = book_.talent(player.class_id, static_cast<std::uint8_t>(row), static_cast<std::uint8_t>(knowledge->talents[row])))
                apply(t->spell_id);
        }
    }
}

void Spells::send_spellbook(Player& player) {
    std::vector<std::uint32_t> ids;
    if (const auto* knowledge = player.get<SpellKnowledge>()) {
        for (const auto& [id, source] : knowledge->known) ids.push_back(id);
        for (std::size_t row = 0; row < kTalentRows; ++row) {
            if (knowledge->talents[row] < 0) continue;
            if (const auto* t = book_.talent(player.class_id, static_cast<std::uint8_t>(row), static_cast<std::uint8_t>(knowledge->talents[row])))
                ids.push_back(t->spell_id);
        }
    }
    std::vector<std::pair<std::uint32_t, std::uint32_t>> cooldowns;
    const auto now = world_.now_ms();
    std::uint8_t secondary = 0;
    if (const auto* cast = player.get<CastState>()) {
        secondary = cast->secondary;
        for (const auto& [id, ready] : cast->cooldowns) {
            if (ready > now) cooldowns.emplace_back(id, static_cast<std::uint32_t>(ready - now));
        }
        // A shared one is sent as that of each of its spells.
        for (const auto& [category, ready] : cast->category_cooldowns) {
            if (ready <= now) continue;
            for (const auto& [id, spell] : book_.all()) {
                if (spell.category_id == category) cooldowns.emplace_back(id, static_cast<std::uint32_t>(ready - now));
            }
        }
    }
    ByteBuffer b;
    b.write_u8(static_cast<std::uint8_t>(std::min<std::size_t>(ids.size(), 255)));
    for (std::size_t i = 0; i < ids.size() && i < 255; ++i) b.write_u32(ids[i]);
    b.write_u8(static_cast<std::uint8_t>(std::min<std::size_t>(cooldowns.size(), 255)));
    for (std::size_t i = 0; i < cooldowns.size() && i < 255; ++i) {
        b.write_u32(cooldowns[i].first);
        b.write_u32(cooldowns[i].second);
    }
    b.write_u8(secondary);
    world_.send_to(player, {Opcode::SMSG_SPELLBOOK, std::move(b)});
}

// ---------------------------------------------------------- talents ---

std::uint8_t Spells::unlocked_talent_rows(const Player& player) const {
    std::uint8_t rows = 0;
    while (rows < kTalentRows && player.level >= talent_row_level(rows)) ++rows;
    return rows;
}

void Spells::send_talents(Player& player, TalentResult result) {
    const auto& knowledge = player.get_or_add<SpellKnowledge>();
    std::vector<const TalentOption*> chosen;
    for (std::size_t row = 0; row < kTalentRows; ++row) {
        if (knowledge.talents[row] < 0) continue;
        if (const auto* t = book_.talent(player.class_id, static_cast<std::uint8_t>(row), static_cast<std::uint8_t>(knowledge.talents[row])))
            chosen.push_back(t);
    }
    const auto now = world_.now_ms();
    const std::uint64_t next = knowledge.talent_changed_at ? knowledge.talent_changed_at + settings_.talent_change_cooldown_ms : 0;
    ByteBuffer b;
    b.write_u8(static_cast<std::uint8_t>(result));
    b.write_u8(unlocked_talent_rows(player));
    b.write_u8(static_cast<std::uint8_t>(chosen.size()));
    for (const auto* t : chosen) {
        b.write_u8(t->row);
        b.write_u8(t->column);
        b.write_u32(t->spell_id);
    }
    b.write_u32(next > now ? static_cast<std::uint32_t>(next - now) : 0u);
    world_.send_to(player, {Opcode::SMSG_TALENTS, std::move(b)});
}

// R7, R8: unlocked row, out of combat, in a rest area, 30 s between changes;
// the previous talent's auras, cooldowns and spell go away in the same tick.
TalentResult Spells::choose_talent(Player& player, std::uint8_t row, std::uint8_t column) {
    if (row >= kTalentRows || column >= kTalentColumns) return TalentResult::TALENT_INVALID;
    const TalentOption* option = book_.talent(player.class_id, row, column);
    if (!option) return TalentResult::TALENT_INVALID;
    if (row >= unlocked_talent_rows(player)) return TalentResult::TALENT_ROW_LOCKED;
    if (auto* combat = world_.services().get<ICombat>(); combat && combat->in_combat(player)) return TalentResult::TALENT_IN_COMBAT;
    if (auto* zones = world_.services().get<IZones>(); zones && !zones->is_rest_area(player.position))
        return TalentResult::TALENT_NOT_RESTING;
    auto& knowledge = player.get_or_add<SpellKnowledge>();
    if (knowledge.talents[row] == column) return TalentResult::TALENT_OK;
    const auto now = world_.now_ms();
    if (knowledge.talent_changed_at && now < knowledge.talent_changed_at + settings_.talent_change_cooldown_ms)
        return TalentResult::TALENT_TOO_SOON;

    std::int8_t previous_column = knowledge.talents[row];
    if (previous_column >= 0) {
        if (const auto* old = book_.talent(player.class_id, row, static_cast<std::uint8_t>(previous_column))) {
            remove_auras_if(player, [&](const Aura& a) { return a.spell->spell_id == old->spell_id && a.caster == player.guid(); });
            if (auto* cast = player.get<CastState>()) {
                cast->cooldowns.erase(old->spell_id);
                if (cast->casting && cast->casting->spell->spell_id == old->spell_id) fail_cast(player, SpellFailReason::SPELL_FAILED_CANCELLED, true);
            }
        }
    }
    knowledge.talents[row] = static_cast<std::int8_t>(column);
    knowledge.talent_changed_at = now;
    if (const SpellTemplate* spell = book_.find(option->spell_id); spell && spell->has(attr_passive))
        execute(player, *spell, &player, player.position, 0, true);

    log::info("talent.changed", {{"character_id", player.guid().counter()}, {"class", static_cast<int>(player.class_id)},
                                 {"row", static_cast<int>(row)}, {"from", static_cast<int>(previous_column)}, {"to", static_cast<int>(column)}});
    metrics().increment("talent_pick_ratio{class=" + std::to_string(player.class_id) + ",row=" + std::to_string(row) +
                        ",column=" + std::to_string(column) + "}");
    send_spellbook(player);
    return TalentResult::TALENT_OK;
}

// ---------------------------------------------------------- trainer ---

// The list the NPC teaches to the player's class, or nullptr (not a trainer,
// wrong class or faction, either of them dead, too far). Needs 08 (ICreatures) for the creature's trainer_id.
const Trainer* Spells::trainer_for(const Player& player, ObjectGuid npc) const {
    Creature* creature = world_.find_creature(npc);
    auto* creatures = world_.services().get<ICreatures>();
    if (!creature || !creatures || !creatures->can_interact(player, *creature, NpcFlag::trainer)) return nullptr;
    const CreatureInfo* info = creatures->info(creature->entry);
    if (!info || info->trainer_id == 0) return nullptr;
    const Trainer* trainer = book_.trainer(info->trainer_id, player.class_id);
    if (!trainer) return nullptr;
    return trainer;
}

TrainerBuyResult Spells::buy_from_trainer(Player& player, ObjectGuid npc, std::uint32_t spell_id) {
    const Trainer* trainer = trainer_for(player, npc);
    if (!trainer) return TrainerBuyResult::TRAINER_BUY_NOT_AVAILABLE;
    auto it = std::find_if(trainer->spells.begin(), trainer->spells.end(), [&](const TrainerSpell& s) { return s.spell_id == spell_id; });
    if (it == trainer->spells.end()) return TrainerBuyResult::TRAINER_BUY_NOT_AVAILABLE;
    if (knows_or_talent(player, spell_id)) return TrainerBuyResult::TRAINER_BUY_ALREADY_KNOWN;
    if (player.level < it->required_level) return TrainerBuyResult::TRAINER_BUY_LEVEL_TOO_LOW;
    auto* money = world_.services().get<IMoney>();
    if (!money) return TrainerBuyResult::TRAINER_BUY_NOT_AVAILABLE;
    // Money and spell change together or not at all; both reach the database
    // in the same character save (one transaction, CharacterStore).
    if (it->cost_copper > 0 && !money->modify_money(player, -static_cast<std::int64_t>(it->cost_copper), MoneyReason::training))
        return TrainerBuyResult::TRAINER_BUY_NOT_ENOUGH_MONEY;
    learn(player, spell_id, LearnSource::trainer, true);
    log::info("spell.learned", {{"character_id", player.guid().counter()}, {"spell_id", spell_id}, {"source", "TRAINER"},
                                {"cost", it->cost_copper}});
    return TrainerBuyResult::TRAINER_BUY_OK;
}

// ------------------------------------------------------------ opcodes ---

void Spells::register_handlers() {
    auto player_of = [this](Session& session) { return world_.player_of(session); };

    world_.opcodes().add(Opcode::CMSG_CAST_SPELL, SessionState::in_world, [this, player_of](Session& session, Packet& packet) {
        Player* player = player_of(session);
        auto cast_id = packet.payload.read_u32();
        auto spell_id = packet.payload.read_u32();
        auto target = packet.payload.read_u64();
        auto x = packet.payload.read_f32();
        auto y = packet.payload.read_f32();
        if (!player || !cast_id || !spell_id || !target || !x || !y || !std::isfinite(*x) || !std::isfinite(*y)) return;
        Position point = player->position;
        point.x = *x;
        point.y = *y;
        if (auto reason = player_cast(*player, *cast_id, *spell_id, ObjectGuid{*target}, point)) {
            ByteBuffer b;
            b.write_u64(player->guid().raw);
            b.write_u32(*cast_id);
            b.write_u32(*spell_id);
            b.write_u8(static_cast<std::uint8_t>(*reason));
            session.send({Opcode::SMSG_SPELL_FAILED, std::move(b)});
        }
    });

    world_.opcodes().add(Opcode::CMSG_CANCEL_CAST, SessionState::in_world, [this, player_of](Session& session, Packet& packet) {
        Player* player = player_of(session);
        auto spell_id = packet.payload.read_u32();
        if (player && spell_id) cancel_cast(*player, *spell_id);
    });

    world_.opcodes().add(Opcode::CMSG_CANCEL_AURA, SessionState::in_world, [this, player_of](Session& session, Packet& packet) {
        Player* player = player_of(session);
        auto spell_id = packet.payload.read_u32();
        if (player && spell_id) cancel_aura(*player, *spell_id);
    });

    world_.opcodes().add(Opcode::CMSG_LEARN_TALENT, SessionState::in_world, [this, player_of](Session& session, Packet& packet) {
        Player* player = player_of(session);
        auto row = packet.payload.read_u8();
        auto column = packet.payload.read_u8();
        if (!player || !row || !column) return;
        send_talents(*player, choose_talent(*player, *row, *column));
    });

    world_.opcodes().add(Opcode::CMSG_TRAINER_LIST, SessionState::in_world, [this, player_of](Session& session, Packet& packet) {
        Player* player = player_of(session);
        auto npc = packet.payload.read_u64();
        if (!player || !npc) return;
        const Trainer* trainer = trainer_for(*player, ObjectGuid{*npc});
        if (!trainer) return;
        ByteBuffer b;
        b.write_u64(*npc);
        b.write_u8(static_cast<std::uint8_t>(std::min<std::size_t>(trainer->spells.size(), 255)));
        for (std::size_t i = 0; i < trainer->spells.size() && i < 255; ++i) {
            const auto& s = trainer->spells[i];
            TrainerSpellState state = TrainerSpellState::TRAINER_SPELL_AVAILABLE;
            if (knows_or_talent(*player, s.spell_id)) state = TrainerSpellState::TRAINER_SPELL_KNOWN;
            else if (player->level < s.required_level) state = TrainerSpellState::TRAINER_SPELL_LEVEL_TOO_LOW;
            b.write_u32(s.spell_id);
            b.write_u32(s.cost_copper);
            b.write_u8(s.required_level);
            b.write_u8(static_cast<std::uint8_t>(state));
        }
        session.send({Opcode::SMSG_TRAINER_LIST, std::move(b)});
    });

    world_.opcodes().add(Opcode::CMSG_TRAINER_BUY_SPELL, SessionState::in_world, [this, player_of](Session& session, Packet& packet) {
        Player* player = player_of(session);
        auto npc = packet.payload.read_u64();
        auto spell_id = packet.payload.read_u32();
        if (!player || !npc || !spell_id) return;
        const TrainerBuyResult result = buy_from_trainer(*player, ObjectGuid{*npc}, *spell_id);
        ByteBuffer b;
        b.write_u32(*spell_id);
        b.write_u8(static_cast<std::uint8_t>(result));
        session.send({Opcode::SMSG_TRAINER_BUY_RESULT, std::move(b)});
    });
}

// ------------------------------------------------------------- events ---

void Spells::subscribe_events() {
    auto& events = world_.events();

    // R6: level 1 spells and the racial; also added when new ones appear in the data.
    events.subscribe<PlayerEnteredWorld>([this](const PlayerEnteredWorld& e) {
        Player* player = world_.find_player(e.player);
        if (!player) return;
        player->get_or_add<SpellKnowledge>();
        for (std::uint32_t id : book_.learn_on_create(player->class_id, player->race_id)) learn(*player, id, LearnSource::create, false);
        apply_passives(*player);
        send_spellbook(*player);
        send_talents(*player, TalentResult::TALENT_INFO);
        send_auras_to(*player, *player);
    });

    events.subscribe<LevelUp>([this](const LevelUp& e) {
        Player* player = world_.find_player(e.player);
        if (!player) return;
        std::uint8_t before = 0;
        while (before < kTalentRows && e.old_level >= talent_row_level(before)) ++before;
        if (unlocked_talent_rows(*player) != before) send_talents(*player, TalentResult::TALENT_INFO);
    });

    // Moving cancels casts that need standing still, and auras that end on moving.
    events.subscribe<EntityMoved>([this](const EntityMoved& e) {
        if (std::hypot(e.to.x - e.from.x, e.to.y - e.from.y) < kMovedEpsilon && e.to.map_id == e.from.map_id) return;
        Entity* unit = world_.find_entity(e.entity);
        if (!unit) return;
        if (auto* cast = unit->get<CastState>(); cast && cast->casting && !e.carried) {
            const SpellTemplate& spell = *cast->casting->spell;
            if ((spell.interrupt_flags & interrupt_on_move) && !spell.has(attr_cast_while_moving) && !(control_flags(*unit) & control_feared))
                fail_cast(*unit, SpellFailReason::SPELL_FAILED_MOVED, true);
        }
        remove_auras_if(*unit, [](const Aura& a) { return (a.spell->aura_interrupt_flags & aura_interrupt_on_move) != 0; });
    });

    events.subscribe<DamageDealt>([this](const DamageDealt& e) { on_damage(e); });

    events.subscribe<EnteredCombat>([this](const EnteredCombat& e) {
        if (Entity* unit = world_.find_entity(e.entity))
            remove_auras_if(*unit, [](const Aura& a) { return (a.spell->aura_interrupt_flags & aura_interrupt_on_combat) != 0; });
    });

    events.subscribe<PlayerDied>([this](const PlayerDied& e) {
        if (Player* player = world_.find_player(e.player)) on_death(*player);
        if (Entity* killer = world_.find_entity(e.killer); killer && e.killer != e.player) run_procs(*killer, ProcEvent::kill, 0, nullptr);
    });
    events.subscribe<CreatureKilled>([this](const CreatureKilled& e) {
        if (Creature* creature = world_.find_creature(e.creature)) on_death(*creature);
        if (Entity* killer = world_.find_entity(e.killer)) run_procs(*killer, ProcEvent::kill, 0, nullptr);
    });
    // An evading creature is immune (08, R11), and what it carried does not follow it home.
    events.subscribe<CreatureEvaded>([this](const CreatureEvaded& e) {
        if (Creature* creature = world_.find_creature(e.creature))
            remove_auras_if(*creature, [](const Aura& a) { return a.spell->is_negative(); });
    });
    events.subscribe<PlayerResurrected>([this](const PlayerResurrected& e) {
        if (Player* player = world_.find_player(e.player)) apply_passives(*player);
    });
}

void Spells::update() {
    finish_casts();
    update_auras();
}

}  // namespace tf::spells
