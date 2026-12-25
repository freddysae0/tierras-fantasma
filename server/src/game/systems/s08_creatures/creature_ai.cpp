// The AI of every creature (docs/sistemas/08-criaturas-y-pnj.md, decisions
// 11-17 and 21, R9-R13, R15, R20, R24-R25): a small state machine.
//
//   idle (wander) --aggro radius / attacked--> combat --leash, 10 s without
//   progress, no path, no target--> evade (immune, back home x1.5, healed)
//   combat --health below flee_health_pct (once)--> flee (6 s) --> combat
//   passive: idle --attacked--> flee (until 6 s without a hit) --> idle, no threat
//   idle and displaced: one that does not wander walks back to its place
//
// Movement is a straight line checked with ITerrain::is_walkable (the spec's
// A* is for later) and goes through IVisibility::relocate, so 21 tells the
// clients. Threat and the melee swings belong to 05 (ICombat).
#include "game/systems/s08_creatures/creatures.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"
#include "common/packet.hpp"
#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s06_spells.hpp"
#include "game/core/contracts/s07_death.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <numbers>

namespace tf::s08 {

namespace {

// What the controls of 06 (R16) take away: a helpless creature does nothing at
// all (a feared one is moved by 06); a held one, also if just rooted, cannot walk.
constexpr std::uint32_t kHelpless = ISpells::control_stunned | ISpells::control_feared | ISpells::control_asleep |
                                    ISpells::control_incapacitated;
constexpr std::uint32_t kHeld = kHelpless | ISpells::control_rooted;

float centre_distance(const Position& a, const Position& b) { return std::hypot(a.x - b.x, a.y - b.y); }

Facing facing_for(float dx, float dy) {
    if (std::abs(dx) > std::abs(dy)) return dx < 0 ? Facing::west : Facing::east;
    return dy < 0 ? Facing::north : Facing::south;
}

}  // namespace

// ------------------------------------------------------------- helpers ---

bool CreaturesService::unit_alive(const Entity& unit) const {
    if (const auto* creature = dynamic_cast<const Creature*>(&unit)) {
        const auto* state = state_of(*creature);
        if (state && state->state == AiState::dead) return false;
    }
    if (const auto* player = dynamic_cast<const Player*>(&unit)) {
        if (auto* death = world_.services().get<IDeath>(); death && death->is_ghost(*player)) return false;
    }
    if (auto* stats = world_.services().get<IUnitStats>()) return stats->is_alive(unit);
    return true;
}

std::uint32_t CreaturesService::control_flags(const Entity& unit) const {
    const auto* spells = world_.services().get<ISpells>();
    return spells ? spells->control_flags(unit) : 0;
}

float CreaturesService::health_pct(const Entity& unit) const {
    auto* stats = world_.services().get<IUnitStats>();
    if (!stats) return 100.0f;
    const auto max = stats->max_health(unit);
    return max == 0 ? 0.0f : 100.0f * static_cast<float>(stats->health(unit)) / static_cast<float>(max);
}

float CreaturesService::distance(const Entity& a, const Entity& b) const {
    if (auto* visibility = world_.services().get<IVisibility>()) return visibility->distance(a, b);
    return std::max(0.0f, centre_distance(a.position, b.position) - a.radius - b.radius);
}

// The gray level of docs/sistemas/04 (WoW's): gray creatures do not aggro (05, R17).
bool CreaturesService::is_gray_for(std::uint8_t creature_level, std::uint8_t player_level) const {
    int gray = 0;
    if (player_level >= 60) gray = player_level - 9;
    else if (player_level >= 40) gray = player_level - player_level / 5 - 1;
    else if (player_level >= 6) gray = player_level - player_level / 10 - 5;
    return creature_level <= gray;
}

// Walls are tiles that are not walkable: sample the segment every half tile.
bool CreaturesService::line_of_sight(const Position& from, const Position& to) const {
    const auto* terrain = world_.services().get<ITerrain>();
    if (!terrain) return true;
    const float length = centre_distance(from, to);
    const int samples = std::max(1, static_cast<int>(length / 0.5f));
    for (int i = 1; i < samples; ++i) {
        const float t = static_cast<float>(i) / static_cast<float>(samples);
        if (!terrain->is_walkable(from.map_id, from.x + (to.x - from.x) * t, from.y + (to.y - from.y) * t)) return false;
    }
    return true;
}

void CreaturesService::send_reaction(const Creature& creature, AiReaction reaction) {
    auto* visibility = world_.services().get<IVisibility>();
    if (!visibility) return;
    Packet packet{Opcode::SMSG_AI_REACTION, {}};
    packet.payload.write_u64(creature.guid().raw);
    packet.payload.write_u8(static_cast<std::uint8_t>(reaction));
    visibility->send_to_nearby(creature, packet, false);
}

CreaturesService::Step CreaturesService::step_towards(Creature& creature, float x, float y, float speed, float dt,
                                                      float stop, bool keep_dry) {
    const float dx = x - creature.position.x;
    const float dy = y - creature.position.y;
    const float dist = std::hypot(dx, dy);
    if (dist <= stop + 0.001f) return Step::arrived;
    if (control_flags(creature) & kHeld) return Step::moving;  // it will, once it is free
    if (const auto* spells = world_.services().get<ISpells>()) {
        speed *= static_cast<float>(std::max(10, 100 + spells->aura_modifier(creature, ISpells::AuraModifier::speed_pct))) / 100.0f;
    }
    const float advance = std::min(speed * dt, dist - stop);
    Position next = creature.position;
    next.x += dx / dist * advance;
    next.y += dy / dist * advance;
    next.facing = facing_for(dx, dy);
    if (auto* terrain = world_.services().get<ITerrain>()) {
        if (!terrain->is_walkable(next.map_id, next.x, next.y)) return Step::blocked;
        // One that ended a chase in the water can still walk out of it.
        if (keep_dry && !terrain->is_dry_land(next.map_id, next.x, next.y) &&
            terrain->is_dry_land(next.map_id, creature.position.x, creature.position.y)) {
            return Step::blocked;
        }
    }
    if (auto* visibility = world_.services().get<IVisibility>()) {
        visibility->relocate(creature, next);
    } else {
        creature.position = next;
    }
    return dist - advance <= stop + 0.001f ? Step::arrived : Step::moving;
}

// --------------------------------------------------------------- tick ---

void CreaturesService::update_ai(Creature& creature, CreatureState& state, float dt) {
    const std::uint32_t control = control_flags(creature);
    const bool helpless = (control & kHelpless) != 0;
    // Waiting to be free is not a lack of progress (R11), and a passive creature
    // gets its whole run afterwards.
    if (control & kHeld) state.last_progress_ms = world_.now_ms();
    switch (state.state) {
        case AiState::idle:
            check_threat(creature, state);
            if (state.state != AiState::idle) return;  // it acts from the next tick on
            if (helpless) return;
            if (is_asleep(creature, state) && !is_displaced(creature, state)) return;
            check_aggro(creature, state);
            if (state.state == AiState::idle) update_idle(creature, state, dt);
            break;
        case AiState::combat:
            if (!helpless) update_combat(creature, state, dt);
            break;
        case AiState::flee:
            if (!helpless) update_flee(creature, state, dt);
            break;
        case AiState::evade: update_evade(creature, state, dt); break;
        case AiState::dead: break;
    }
}

// R25: with nobody around, idle creatures cost nothing (checked once a second).
bool CreaturesService::is_asleep(Creature& creature, CreatureState& state) {
    const auto now = world_.now_ms();
    if (now >= state.next_sleep_check_ms) {
        state.next_sleep_check_ms = now + settings_.sleep_check_ms;
        auto* visibility = world_.services().get<IVisibility>();
        state.asleep = visibility && visibility->players_near(creature.position, settings_.sleep_radius).empty();
    }
    if (!state.asleep) metrics().increment("creatures.awake_ticks");
    return state.asleep;
}

// One that does not wander has a place of its own (an NPC at its post), and has
// to be back there even if nobody is looking.
bool CreaturesService::is_displaced(const Creature& creature, const CreatureState& state) const {
    return state.movement != MovementType::wander && centre_distance(creature.position, state.home) > 0.05f;
}

// Misses, taunts and harmless hostile spells add threat without a DamageDealt:
// whoever is on the table of an idle creature has attacked it. Doing nothing
// would leave both in combat forever (05, R19).
void CreaturesService::check_threat(Creature& creature, CreatureState& state) {
    auto* combat = world_.services().get<ICombat>();
    const ObjectGuid source = combat ? combat->top_threat(creature) : ObjectGuid{};
    if (source.empty()) return;
    Entity* attacker = world_.find_entity(source);
    if (attacker && unit_alive(*attacker)) {
        attacked_by(creature, state, *attacker);
    } else {
        combat->remove_threat(creature, source);
    }
}

// R27: how close it has to be to notice someone hidden.
float CreaturesService::sight_of_hidden(const Creature& creature, const Entity& candidate) const {
    const auto* spells = world_.services().get<ISpells>();
    const auto* player = dynamic_cast<const Player*>(&candidate);
    const std::uint32_t flags = spells && player ? spells->control_flags(candidate) : 0;
    if (flags & ISpells::control_invisible) return -1.0f;
    if (!(flags & ISpells::control_stealthed)) return std::numeric_limits<float>::max();
    const float dx = candidate.position.x - creature.position.x, dy = candidate.position.y - creature.position.y;
    bool in_front = false;  // the quarter it looks at
    switch (creature.position.facing) {
        case Facing::south: in_front = dy >= std::abs(dx); break;
        case Facing::north: in_front = -dy >= std::abs(dx); break;
        case Facing::east: in_front = dx >= std::abs(dy); break;
        case Facing::west: in_front = -dx >= std::abs(dy); break;
    }
    if (!in_front) return settings_.stealth_behind;
    const float levels = static_cast<float>(creature.level) - static_cast<float>(player->level);
    return std::clamp(settings_.stealth_front + levels * settings_.stealth_per_level, settings_.stealth_front_min, settings_.stealth_front_max);
}

// R9 and R20, at most every 250 ms (R24).
void CreaturesService::check_aggro(Creature& creature, CreatureState& state) {
    const auto now = world_.now_ms();
    if (now < state.next_aggro_check_ms) return;
    state.next_aggro_check_ms = now + settings_.aggro_check_ms;
    const auto& tmpl = *state.tmpl;
    if (!tmpl.attacks_first()) return;
    auto* visibility = world_.services().get<IVisibility>();
    if (!visibility) return;
    const bool guard = tmpl.is_guard();

    Entity* best = nullptr;
    float best_distance = 1e9f;
    auto consider = [&](Entity& candidate, float radius) {
        const float d = distance(creature, candidate);
        radius = std::min(radius, sight_of_hidden(creature, candidate));
        if (d > radius || d >= best_distance || !unit_alive(candidate)) return;
        if (!line_of_sight(creature.position, candidate.position)) return;
        best = &candidate;
        best_distance = d;
    };

    const float search = (guard ? settings_.guard_radius : 12.0f) + creature.radius + 2.0f;
    if (guard) {
        // Guards: hostile creatures, and enemy players that 05 lets them attack
        // (marked for PvP).
        auto* combat = world_.services().get<ICombat>();
        for (Entity* entity : visibility->entities_near(creature.position, search)) {
            if (entity->guid() == creature.guid()) continue;
            if (auto* other = dynamic_cast<Creature*>(entity)) {
                const auto* other_state = state_of(*other);
                if (other_state && other_state->tmpl->faction_code() == CreatureFactionCode::hostile &&
                    other_state->state != AiState::evade) {
                    consider(*other, settings_.guard_radius);
                }
            } else if (auto* player = dynamic_cast<Player*>(entity)) {
                if (player->faction != creature.faction && combat && combat->can_attack(creature, *player)) {
                    consider(*player, settings_.guard_radius);
                }
            }
        }
    } else {
        for (Player* player : visibility->players_near(creature.position, search)) {
            if (is_gray_for(creature.level, player->level)) continue;
            // 05, decision 26: clamp(6 + (creature - player) / 2, 2, 12) tiles.
            const float radius = tmpl.aggro_radius_override > 0
                                     ? tmpl.aggro_radius_override
                                     : std::clamp(6.0f + (static_cast<float>(creature.level) - player->level) / 2.0f, 2.0f, 12.0f);
            consider(*player, radius);
        }
    }
    if (best) start_combat(creature, state, *best, true);
}

void CreaturesService::update_idle(Creature& creature, CreatureState& state, float dt) {
    if (is_displaced(creature, state)) {
        step_home(creature, state, state.tmpl->speed_run, dt);
        return;
    }
    if (state.movement != MovementType::wander) return;
    const auto now = world_.now_ms();
    if (!state.wander_to) {
        if (now < state.next_wander_ms) return;
        const float angle = std::uniform_real_distribution<float>(0.0f, 2.0f * std::numbers::pi_v<float>)(rng_);
        const float dist = std::uniform_real_distribution<float>(0.0f, state.wander_radius)(rng_);
        Position to = state.home;
        to.x += dist * std::cos(angle);
        to.y += dist * std::sin(angle);
        state.wander_to = to;
    }
    const auto step = step_towards(creature, state.wander_to->x, state.wander_to->y, state.tmpl->speed_walk, dt, 0.05f, true);
    if (step != Step::moving) {
        state.wander_to.reset();
        state.next_wander_ms = now + std::uniform_int_distribution<std::uint32_t>(4000, 10000)(rng_);
    }
}

// --------------------------------------------------------------- combat ---

void CreaturesService::start_combat(Creature& creature, CreatureState& state, Entity& target, bool help) {
    if (state.state == AiState::combat || state.state == AiState::evade || state.state == AiState::dead) return;
    if (state.state == AiState::flee) return;
    state.state = AiState::combat;
    state.target = target.guid();
    state.combat_start = creature.position;
    state.last_progress_ms = world_.now_ms();
    state.fled_this_combat = false;
    state.attacking = false;
    state.ranged_failed = false;
    state.wander_to.reset();
    if (auto* combat = world_.services().get<ICombat>()) combat->add_threat(creature, target, 0.0f);
    send_reaction(creature, AiReaction::AI_REACTION_AGGRO);
    metrics().increment("creatures.aggro");
    if (help) call_for_help(creature, state, target);
}

// R12: same assist_group within assist_radius, and the whole pack.
void CreaturesService::call_for_help(Creature& creature, CreatureState& state, Entity& target) {
    bool helped = false;
    for (const auto guid : std::vector<ObjectGuid>(managed_.begin(), managed_.end())) {
        if (guid == creature.guid()) continue;
        Creature* other = world_.find_creature(guid);
        auto* other_state = other ? state_of(*other) : nullptr;
        if (!other_state || other_state->state != AiState::idle) continue;
        const bool same_pack = state.pack_id != 0 && other_state->pack_id == state.pack_id;
        const bool same_group = state.tmpl->assist_group != 0 && other_state->tmpl->assist_group == state.tmpl->assist_group &&
                                other->position.map_id == creature.position.map_id &&
                                centre_distance(other->position, creature.position) <= state.tmpl->assist_radius;
        if (!same_pack && !same_group) continue;
        start_combat(*other, *other_state, target, false);
        helped = true;
    }
    if (helped) send_reaction(creature, AiReaction::AI_REACTION_CALL_HELP);
}

void CreaturesService::on_damage(const DamageDealt& event) {
    const auto now = world_.now_ms();
    if (Creature* attacker = world_.find_creature(event.attacker)) {
        if (auto* state = state_of(*attacker)) state->last_progress_ms = now;
    }
    Creature* victim = world_.find_creature(event.victim);
    auto* state = victim ? state_of(*victim) : nullptr;
    if (!state || state->state == AiState::dead || state->state == AiState::evade) return;
    state->last_progress_ms = now;
    if (state->state != AiState::idle) return;
    if (Entity* attacker = world_.find_entity(event.attacker)) attacked_by(*victim, *state, *attacker);
}

// An idle creature is attacked, whether it hurts or not.
void CreaturesService::attacked_by(Creature& creature, CreatureState& state, Entity& attacker) {
    state.last_progress_ms = world_.now_ms();
    if (state.tmpl->ai_type == AiType::passive) {
        start_flee(creature, state, attacker.guid());  // R9: passive creatures run away
    } else {
        start_combat(creature, state, attacker, true);
    }
}

void CreaturesService::update_combat(Creature& creature, CreatureState& state, float dt) {
    auto* combat = world_.services().get<ICombat>();
    ObjectGuid target_guid = combat ? combat->top_threat(creature) : ObjectGuid{};
    if (target_guid.empty()) target_guid = state.target;
    Entity* target = world_.find_entity(target_guid);
    const auto* prey = dynamic_cast<const Creature*>(target);  // of a guard (R20)
    if (!target || target->position.map_id != creature.position.map_id || !unit_alive(*target) || (prey && is_evading(*prey))) {
        if (combat && !target_guid.empty()) combat->remove_threat(creature, target_guid);
        state.target = {};
        if (combat && !combat->top_threat(creature).empty()) return;  // next victim on the next tick
        evade(creature, state, "NO_TARGET");
        return;
    }
    if (state.target != target_guid) state.attacking = false;
    state.target = target_guid;

    if (centre_distance(creature.position, state.combat_start) > state.tmpl->leash_radius) {
        evade(creature, state, "LEASH_DISTANCE");
        return;
    }
    if (world_.now_ms() - state.last_progress_ms > settings_.no_progress_ms) {
        evade(creature, state, "NO_PROGRESS");
        return;
    }
    if (state.tmpl->flee_health_pct > 0 && !state.fled_this_combat &&
        health_pct(creature) < static_cast<float>(state.tmpl->flee_health_pct)) {
        start_flee(creature, state, target_guid);
        return;
    }

    const bool ranged = state.tmpl->preferred_range > 0 && !state.ranged_failed;
    const float reach = ranged ? state.tmpl->preferred_range : settings_.melee_reach;
    if (distance(creature, *target) > reach) {
        if (state.attacking && !ranged && combat) {
            combat->stop_attack(creature);
            state.attacking = false;
        }
        const float stop = reach * 0.9f + creature.radius + target->radius;
        const auto step = step_towards(creature, target->position.x, target->position.y, state.tmpl->speed_run, dt, stop);
        if (step == Step::blocked) evade(creature, state, "NO_PATH");
        return;
    }
    if (!state.attacking && combat) {
        state.attacking = combat->start_attack(creature, *target, ranged);
        if (!state.attacking && ranged) state.ranged_failed = true;  // no ranged swing: close in
    }
}

// R13 and R9 (passive creatures).
void CreaturesService::start_flee(Creature& creature, CreatureState& state, ObjectGuid from) {
    state.state = AiState::flee;
    state.flee_from = from;
    state.flee_until_ms = world_.now_ms() + settings_.flee_ms;
    state.fled_this_combat = true;
    state.wander_to.reset();
    if (state.attacking) {
        if (auto* combat = world_.services().get<ICombat>()) combat->stop_attack(creature);
        state.attacking = false;
    }
    send_reaction(creature, AiReaction::AI_REACTION_FLEE);
    metrics().increment("creatures.flee");
}

void CreaturesService::update_flee(Creature& creature, CreatureState& state, float dt) {
    // A passive creature hit again on the run keeps running, and the fight goes on.
    if (state.tmpl->ai_type == AiType::passive) state.flee_until_ms = state.last_progress_ms + settings_.flee_ms;
    if (world_.now_ms() >= state.flee_until_ms) {
        if (state.tmpl->ai_type == AiType::passive) {
            // Nobody is after it: off the threat table, or both would stay in
            // combat forever (05, R19). Not an evade: it can be hunted again.
            if (auto* combat = world_.services().get<ICombat>()) combat->clear_threat(creature);
            state.state = AiState::idle;  // and back home: strolling, or straight if it does not wander
            state.next_wander_ms = world_.now_ms() + 2000;
        } else {
            state.state = AiState::combat;
            state.last_progress_ms = world_.now_ms();
        }
        return;
    }
    const Entity* from = world_.find_entity(state.flee_from);
    const Position away_from = from ? from->position : state.combat_start;
    float dx = creature.position.x - away_from.x;
    float dy = creature.position.y - away_from.y;
    const float length = std::hypot(dx, dy);
    if (length < 0.01f) {
        dx = 1.0f;
        dy = 0.0f;
    } else {
        dx /= length;
        dy /= length;
    }
    // Aim far away; a blocked step just leaves it in place this tick.
    step_towards(creature, creature.position.x + dx * 10.0f, creature.position.y + dy * 10.0f, state.tmpl->speed_run, dt, 0.0f);
}

// ---------------------------------------------------------------- evade ---

// R11: threat and tap gone, immune (is_evading), back home at x1.5.
void CreaturesService::evade(Creature& creature, CreatureState& state, const char* reason) {
    state.state = AiState::evade;
    state.target = {};
    state.wander_to.reset();
    if (auto* combat = world_.services().get<ICombat>()) {
        combat->stop_attack(creature);
        combat->clear_threat(creature);
    }
    state.attacking = false;
    send_reaction(creature, AiReaction::AI_REACTION_EVADE);
    metrics().increment(std::string("creatures.evade.") + reason);
    log::info("creature.evade", {{"entry", creature.entry}, {"reason", reason}});
    world_.events().publish(CreatureEvaded{creature.guid(), creature.entry});
}

// In a straight line; if it is blocked, it is put back.
CreaturesService::Step CreaturesService::step_home(Creature& creature, const CreatureState& state, float speed, float dt) {
    const auto step = step_towards(creature, state.home.x, state.home.y, speed, dt, 0.05f);
    if (step != Step::blocked) return step;
    if (auto* visibility = world_.services().get<IVisibility>()) {
        visibility->relocate(creature, state.home);
    } else {
        creature.position = state.home;
    }
    return Step::arrived;
}

void CreaturesService::update_evade(Creature& creature, CreatureState& state, float dt) {
    if (step_home(creature, state, state.tmpl->speed_run * settings_.evade_speed_mult, dt) != Step::arrived) return;
    // What it was dealt on the way does not count either (R11).
    if (auto* combat = world_.services().get<ICombat>()) combat->clear_threat(creature);
    if (auto* stats = world_.services().get<IUnitStats>()) {
        stats->set_health(creature, stats->max_health(creature));
        stats->modify_power(creature, static_cast<std::int32_t>(stats->max_power(creature)));
    }
    state.state = AiState::idle;
    state.next_wander_ms = world_.now_ms() + std::uniform_int_distribution<std::uint32_t>(2000, 6000)(rng_);
}

}  // namespace tf::s08
