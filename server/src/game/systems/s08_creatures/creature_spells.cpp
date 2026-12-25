// Creatures casting (docs/sistemas/08-criaturas-y-pnj.md, R14): which spell,
// at whom and when. 06 does the rest: cast bar, interrupts, cooldowns, effects.
#include "common/metrics.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s06_spells.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/systems/s08_creatures/creatures.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <cmath>

namespace tf::s08 {

namespace {

constexpr std::uint32_t kSpellCheckMs = 250;   // R24: nobody thinks about spells every tick
constexpr std::uint64_t kUsedUp = ~0ull;       // cooldown 0: once per fight
constexpr float kAllyRange = 20.0f;            // for a spell whose range is not known

Facing facing_to(const Position& from, const Position& to) {
    const float dx = to.x - from.x, dy = to.y - from.y;
    if (std::abs(dx) > std::abs(dy)) return dx < 0 ? Facing::west : Facing::east;
    return dy < 0 ? Facing::north : Facing::south;
}

}  // namespace

// The one it is after first; of the others, only the ones it can reach and see.
Entity* CreaturesService::spell_target(Creature& creature, const CreatureState& state, SpellTarget who, float range) {
    if (who == SpellTarget::self) return &creature;
    const auto reachable = [&](const Entity& unit) {
        return unit.position.map_id == creature.position.map_id && unit_alive(unit) &&
               (range <= 0 || distance(creature, unit) <= range) && line_of_sight(creature.position, unit.position);
    };
    if (who == SpellTarget::victim) {
        Entity* victim = world_.find_entity(state.target);
        return victim && reachable(*victim) ? victim : nullptr;
    }
    if (who == SpellTarget::lowest_ally) {
        auto* visibility = world_.services().get<IVisibility>();
        Creature* best = nullptr;
        float lowest = 100.0f;  // unhurt allies need nothing
        for (Entity* unit : visibility ? visibility->entities_near(creature.position, (range > 0 ? range : kAllyRange) + 2.0f)
                                       : std::vector<Entity*>{&creature}) {
            auto* ally = dynamic_cast<Creature*>(unit);
            const auto* ally_state = ally ? state_of(*ally) : nullptr;
            if (!ally_state || ally_state->tmpl->faction_code() != state.tmpl->faction_code() || !in_combat(*ally)) continue;
            const float pct = health_pct(*ally);
            if (pct >= lowest || (ally != &creature && !reachable(*ally))) continue;
            best = ally;
            lowest = pct;
        }
        return best;
    }
    std::vector<Entity*> candidates;
    for (Player* player : fights_.participants(creature.guid())) {
        if (reachable(*player)) candidates.push_back(player);
    }
    if (candidates.empty()) {
        const auto* combat = world_.services().get<ICombat>();
        for (const auto guid : combat ? combat->threat_list(creature) : std::vector<ObjectGuid>{}) {
            Entity* unit = world_.find_entity(guid);
            if (unit && reachable(*unit)) candidates.push_back(unit);
        }
    }
    if (candidates.empty()) return spell_target(creature, state, SpellTarget::victim, range);
    if (who == SpellTarget::farthest) {
        return *std::max_element(candidates.begin(), candidates.end(), [&](const Entity* a, const Entity* b) {
            return distance(creature, *a) < distance(creature, *b);
        });
    }
    return candidates[std::uniform_int_distribution<std::size_t>(0, candidates.size() - 1)(rng_)];
}

bool CreaturesService::cast_at(Creature& creature, CreatureState& state, std::uint32_t spell_id, SpellTarget who) {
    auto* spells = world_.services().get<ISpells>();
    if (!spells || spells->is_casting(creature)) return false;
    const auto* facts = data_.spell_facts(spell_id);
    Entity* target = spell_target(creature, state, who, facts ? facts->range : 0.0f);
    if (!target) return false;
    // A blast around itself is wasted if the one it fights is not there yet.
    if (facts && facts->radius > 0) {
        const Entity* victim = world_.find_entity(state.target);
        if (!victim || distance(creature, *victim) > facts->radius) return false;
    }
    if (target != &creature) creature.position.facing = facing_to(creature.position, target->position);
    if (!spells->cast(creature, spell_id, target->guid())) return false;
    metrics().increment("creatures.casts");
    return true;
}

void CreaturesService::ready_spells(CreatureState& state) {
    const auto now = world_.now_ms();
    state.spell_ready.clear();
    for (const auto& spell : state.tmpl->spells) state.spell_ready.push_back(now + spell.initial_ms);
    state.next_spell_check_ms = now;
}

bool CreaturesService::cast_own_spell(Creature& creature, CreatureState& state) {
    const auto now = world_.now_ms();
    const auto& spells = state.tmpl->spells;
    if (spells.empty() || now < state.next_spell_check_ms || state.spell_ready.size() != spells.size()) return false;
    state.next_spell_check_ms = now + kSpellCheckMs;
    for (std::size_t i = 0; i < spells.size(); ++i) {
        const auto& spell = spells[i];
        if (now < state.spell_ready[i]) continue;
        if (!spell.phase.empty() && (!state.phase || state.phase->id != spell.phase)) continue;
        if (spell.below_health_pct < 100 && health_pct(creature) >= static_cast<float>(spell.below_health_pct)) continue;
        if (!cast_at(creature, state, spell.spell_id, spell.target)) continue;
        // Counted from the start of the cast: interrupting it does not bring it back sooner.
        state.spell_ready[i] = spell.cooldown_ms == 0 ? kUsedUp : now + spell.cooldown_ms;
        return true;
    }
    return false;
}

}  // namespace tf::s08
