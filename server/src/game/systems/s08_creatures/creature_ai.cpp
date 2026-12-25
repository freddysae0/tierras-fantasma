// The AI of every creature (docs/sistemas/08-criaturas-y-pnj.md, decisions
// 11-17 and 21, R9-R13, R15, R20, R24-R25): a small state machine.
//
//   idle (wander) --aggro radius / attacked--> combat --leash, 10 s without
//   progress, no path, no target--> evade (immune, back home x1.5, healed)
//   combat --health below flee_health_pct (once)--> flee (6 s) --> combat
//   passive: idle --attacked--> flee (until 6 s without a hit) --> idle, no threat
//   idle and displaced: one that does not wander walks back to its place
//
// Movement is a straight line while nothing is in the way, and otherwise the way
// that pathfinder.hpp finds round it (R10). It goes through IVisibility::relocate,
// so 21 tells the clients. Threat and the melee swings belong to 05 (ICombat).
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
        if (!terrain->is_walkable(next.map_id, next.x, next.y)) {
            // Whoever stands where it should not may still walk off that tile.
            const bool same_tile = std::floor(next.x) == std::floor(creature.position.x) &&
                                   std::floor(next.y) == std::floor(creature.position.y);
            if (!same_tile) return Step::blocked;
        }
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

// R10: straight if it can be; if not, by the way round. It looks again every
// path_check_ms, or when the goal has moved: preys do not stand still.
CreaturesService::Step CreaturesService::walk_to(Creature& creature, CreatureState& state, float x, float y, float speed,
                                                 float dt, float stop, bool keep_dry) {
    if (std::hypot(x - creature.position.x, y - creature.position.y) <= stop + 0.001f) {
        state.path.clear();
        return Step::arrived;
    }
    if (control_flags(creature) & kHeld) return Step::moving;
    const auto* terrain = world_.services().get<ITerrain>();
    if (!terrain) return step_towards(creature, x, y, speed, dt, stop, keep_dry);

    const auto now = world_.now_ms();
    if (now >= state.next_path_check_ms || std::hypot(x - state.path_goal.x, y - state.path_goal.y) > 1.0f) {
        const auto map_id = creature.position.map_id;
        const bool dry = keep_dry && terrain->is_dry_land(map_id, creature.position.x, creature.position.y);
        const TileWalkableFn walkable = [terrain, map_id, dry](int tile_x, int tile_y) {
            const float tx = static_cast<float>(tile_x) + 0.5f, ty = static_cast<float>(tile_y) + 0.5f;
            return dry ? terrain->is_dry_land(map_id, tx, ty) : terrain->is_walkable(map_id, tx, ty);
        };
        const PathPoint from{creature.position.x, creature.position.y}, to{x, y};
        state.next_path_check_ms = now + settings_.path_check_ms;
        state.path_goal = to;
        if (segment_clear(from, to, walkable)) {
            state.path.clear();
        } else {
            std::vector<PathPoint> way;
            const auto result = paths_.find(from, to, walkable, way);
            metrics().increment("creatures.path_searches");
            if (result == PathResult::found) {
                state.path = std::move(way);
                state.path_next = 0;
            } else if (result == PathResult::none) {
                metrics().increment("creatures.path_failures");
                state.path.clear();
                return Step::blocked;
            } else {
                // Its turn comes on another tick; meanwhile it goes on as it was going.
                metrics().increment("creatures.path_deferred");
                state.next_path_check_ms = now;
                if (state.path.empty()) return Step::moving;
            }
        }
    }
    if (state.path.empty()) {
        if (const auto step = step_towards(creature, x, y, speed, dt, stop, keep_dry); step != Step::blocked) return step;
        state.next_path_check_ms = now;  // something is in the way after all
        return Step::moving;
    }
    if (state.path_next >= state.path.size()) return Step::moving;  // as close as it gets, until it looks again
    const auto& next = state.path[state.path_next];
    if (step_towards(creature, next.x, next.y, speed, dt, 0.02f, keep_dry) != Step::moving) ++state.path_next;
    return Step::moving;
}

// --------------------------------------------------------------- tick ---

void CreaturesService::update_ai(Creature& creature, CreatureState& state, float dt) {
    state.asleep = false;  // only the awake ones get here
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
            if (!is_displaced(creature, state) && falls_asleep(creature, state)) return;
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
// update() does not visit it again until something wakes it: a player close by
// (wake_near_players), a blow, a fight.
bool CreaturesService::falls_asleep(Creature& creature, CreatureState& state) {
    if (!world_.services().get<IVisibility>()) return false;
    // wake_near_players() goes round once per sleep_check_ms: one round without it is enough.
    state.asleep = world_.now_ms() > state.seen_ms + settings_.sleep_check_ms;
    if (state.asleep) awake_.erase(creature.guid());
    return state.asleep;
}

// One that does not wander has a place of its own (an NPC at its post), and has
// to be back there even if nobody is looking.
bool CreaturesService::is_displaced(const Creature& creature, const CreatureState& state) const {
    return state.movement == MovementType::idle && !state.tmpl->stationary && centre_distance(creature.position, state.home) > 0.05f;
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
    if (state.movement == MovementType::patrol) update_patrol(creature, state, dt);
    if (state.movement != MovementType::wander || state.tmpl->stationary) return;
    const auto now = world_.now_ms();
    if (!state.wander_to) {
        if (now < state.next_wander_ms) return;
        const float angle = std::uniform_real_distribution<float>(0.0f, 2.0f * std::numbers::pi_v<float>)(rng_);
        const float dist = std::uniform_real_distribution<float>(0.0f, state.wander_radius)(rng_);
        Position to = state.home;
        to.x += dist * std::cos(angle);
        to.y += dist * std::sin(angle);
        const auto* terrain = world_.services().get<ITerrain>();
        const bool dry = terrain && terrain->is_dry_land(to.map_id, creature.position.x, creature.position.y);  // not one of the water
        if (terrain && !(dry ? terrain->is_dry_land(to.map_id, to.x, to.y) : terrain->is_walkable(to.map_id, to.x, to.y))) {
            // A wall, the sea: it thinks of another one.
            state.next_wander_ms = now + settings_.sleep_check_ms;
            return;
        }
        state.wander_to = to;
        state.next_path_check_ms = 0;
    }
    const auto step = walk_to(creature, state, state.wander_to->x, state.wander_to->y, state.tmpl->speed_walk, dt, 0.05f, true);
    const bool at_home = centre_distance(creature.position, state.home) <= state.wander_radius + 1.0f;  // or it is coming back
    if (step != Step::moving || (at_home && leaves_wander_area(state))) {
        state.path.clear();
        state.wander_to.reset();
        state.next_wander_ms = now + std::uniform_int_distribution<std::uint32_t>(4000, 10000)(rng_);
    }
}

// On the other side of a wall may be close, and the way there long.
bool CreaturesService::leaves_wander_area(const CreatureState& state) const {
    return std::any_of(state.path.begin(), state.path.end(), [&](const PathPoint& p) {
        return std::hypot(p.x - state.home.x, p.y - state.home.y) > state.wander_radius + 2.0f;
    });
}

// Its round, from stop to stop. A fight breaks it off where it is, and it goes on afterwards.
void CreaturesService::update_patrol(Creature& creature, CreatureState& state, float dt) {
    if (!state.patrol || state.tmpl->stationary || world_.now_ms() < state.patrol_wait_until_ms) return;
    const auto& stops = state.patrol->stops;
    const auto& stop = stops[state.patrol_stop];
    const auto step = walk_to(creature, state, stop.x, stop.y, state.tmpl->speed_walk, dt, 0.05f);
    if (step == Step::moving) return;
    // No way to this one: on to the next, without hurry.
    state.patrol_wait_until_ms = world_.now_ms() + (step == Step::arrived ? stop.wait_ms : 1000);
    if (stops.size() < 2) return;
    if (state.patrol->loop) {
        state.patrol_stop = (state.patrol_stop + 1) % stops.size();
        return;
    }
    if (state.patrol_stop + 1 == stops.size()) state.patrol_back = true;
    if (state.patrol_stop == 0) state.patrol_back = false;
    if (state.patrol_back) --state.patrol_stop;
    else ++state.patrol_stop;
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
    state.path.clear();
    state.next_path_check_ms = 0;
    state.blocked_since_ms = 0;
    if (state.movement == MovementType::patrol) state.home = creature.position;  // it comes back to its round here
    awake_.insert(creature.guid());
    ready_spells(state);
    if (auto* combat = world_.services().get<ICombat>()) combat->add_threat(creature, target, 0.0f);
    send_reaction(creature, AiReaction::AI_REACTION_AGGRO);
    metrics().increment("creatures.aggro");
    if (state.tmpl->script) fights_.start(creature, state, *state.tmpl->script);
    if (help) call_for_help(creature, state, target);
}

// R12: same assist_group within assist_radius, and the whole pack.
void CreaturesService::call_for_help(Creature& creature, CreatureState& state, Entity& target) {
    std::vector<ObjectGuid> friends;
    if (auto pack = packs_.find(state.pack); state.pack.pack_id != 0 && pack != packs_.end()) friends = pack->second;
    auto* visibility = world_.services().get<IVisibility>();
    if (visibility && state.tmpl->assist_group != 0) {
        for (const Entity* entity : visibility->entities_near(creature.position, state.tmpl->assist_radius + 1.0f)) {
            if (entity->guid().type() != GuidType::creature) continue;
            const auto* other = state_of(static_cast<const Creature&>(*entity));
            if (other && other->tmpl->assist_group == state.tmpl->assist_group &&
                centre_distance(entity->position, creature.position) <= state.tmpl->assist_radius) {
                friends.push_back(entity->guid());
            }
        }
    }
    bool helped = false;
    for (const auto guid : friends) {
        if (guid == creature.guid()) continue;
        Creature* other = world_.find_creature(guid);
        auto* other_state = other ? state_of(*other) : nullptr;
        if (!other_state || other_state->state != AiState::idle) continue;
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
    awake_.insert(victim->guid());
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
    // Off the table in a scripted fight means out of the arena: nobody runs after it.
    if (target_guid.empty() && !(combat && state.in_script)) target_guid = state.target;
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

    // A scripted fight ends when its arena is empty (boss_fights.cpp), not for
    // running after somebody nor for a while without a blow.
    const bool too_far = state.in_script
                             ? centre_distance(creature.position, state.home) > state.tmpl->script->arena_radius + 3.0f
                             : centre_distance(creature.position, state.combat_start) > state.tmpl->leash_radius;
    if (too_far) {
        evade(creature, state, "LEASH_DISTANCE");
        return;
    }
    const bool called = state.in_script || !state.summoner.empty();
    if (!called && world_.now_ms() - state.last_progress_ms > settings_.no_progress_ms) {
        evade(creature, state, "NO_PROGRESS");
        return;
    }
    const auto* spells = world_.services().get<ISpells>();
    if (spells && spells->is_casting(creature)) {  // it stands still until it is done
        stop_swinging(creature, state);
        return;
    }
    if (state.tmpl->flee_health_pct > 0 && !state.fled_this_combat &&
        health_pct(creature) < static_cast<float>(state.tmpl->flee_health_pct)) {
        start_flee(creature, state, target_guid);
        return;
    }
    if (cast_own_spell(creature, state)) {
        if (state.state != AiState::combat) return;  // it was its last one
        if (spells && spells->is_casting(creature)) stop_swinging(creature, state);
        return;
    }
    if (state.tmpl->casts_from_afar) {
        fight_from_afar(creature, state, *target, dt);
        return;
    }

    const bool ranged = state.tmpl->preferred_range > 0 && !state.ranged_failed;
    const float reach = ranged ? state.tmpl->preferred_range : settings_.melee_reach;
    if (distance(creature, *target) > reach) {
        if (!ranged) stop_swinging(creature, state);
        approach(creature, state, *target, reach, dt);
        return;
    }
    state.blocked_since_ms = 0;
    if (!state.attacking && combat) {
        state.attacking = combat->start_attack(creature, *target, ranged);
        if (!state.attacking && ranged) state.ranged_failed = true;  // no ranged swing: close in
    }
}

void CreaturesService::stop_swinging(Creature& creature, CreatureState& state) {
    if (!state.attacking) return;
    if (auto* combat = world_.services().get<ICombat>()) combat->stop_attack(creature);
    state.attacking = false;
}

void CreaturesService::approach(Creature& creature, CreatureState& state, const Entity& target, float reach, float dt) {
    if (state.tmpl->stationary) return;
    if (state.phase && state.phase->movement != script::Movement::chase) {
        if (state.phase->movement == script::Movement::home) {
            walk_to(creature, state, state.home.x, state.home.y, state.tmpl->speed_run, dt, 0.05f);
        }
        return;
    }
    const float stop = reach * 0.9f + creature.radius + target.radius;
    if (walk_to(creature, state, target.position.x, target.position.y, state.tmpl->speed_run, dt, stop) != Step::blocked) {
        state.blocked_since_ms = 0;
        return;
    }
    // Only a boss, and whoever it calls, waits for a while: the others give up.
    const auto now = world_.now_ms();
    if (state.blocked_since_ms == 0) state.blocked_since_ms = now;
    const bool patient = state.in_script || !state.summoner.empty();
    if (!patient || now - state.blocked_since_ms > settings_.no_progress_ms) evade(creature, state, "NO_PATH");
}

// Casters and archers (R10): at preferred_range and with their prey in sight.
// Between spells they only swing at whoever is next to them.
void CreaturesService::fight_from_afar(Creature& creature, CreatureState& state, Entity& target, float dt) {
    const float gap = distance(creature, target);
    if (gap > state.tmpl->preferred_range || !line_of_sight(creature.position, target.position)) {
        stop_swinging(creature, state);
        // Out of sight: closer, round the corner.
        approach(creature, state, target, gap > state.tmpl->preferred_range ? state.tmpl->preferred_range : settings_.melee_reach, dt);
        return;
    }
    state.blocked_since_ms = 0;
    const bool may_walk = !state.tmpl->stationary && (!state.phase || state.phase->movement == script::Movement::chase);
    if (state.tmpl->keep_distance && may_walk && gap < state.tmpl->preferred_range / 2.0f) {
        const float dx = creature.position.x - target.position.x, dy = creature.position.y - target.position.y;
        const float length = std::max(0.01f, std::hypot(dx, dy));
        const float x = creature.position.x + dx / length * 2.0f, y = creature.position.y + dy / length * 2.0f;
        const Position& tied_to = state.in_script ? state.home : state.combat_start;
        const float rope = 0.8f * (state.in_script ? state.tmpl->script->arena_radius : state.tmpl->leash_radius);
        if (std::hypot(x - tied_to.x, y - tied_to.y) < rope &&
            step_towards(creature, x, y, state.tmpl->speed_run, dt, 0.0f) != Step::blocked) {
            stop_swinging(creature, state);
            return;
        }
    }
    if (gap > settings_.melee_reach) {
        stop_swinging(creature, state);
    } else if (auto* combat = world_.services().get<ICombat>(); combat && !state.attacking) {
        state.attacking = combat->start_attack(creature, target, false);
    }
}

// R13 and R9 (passive creatures).
void CreaturesService::start_flee(Creature& creature, CreatureState& state, ObjectGuid from) {
    state.state = AiState::flee;
    state.flee_from = from;
    state.flee_until_ms = world_.now_ms() + settings_.flee_ms;
    state.fled_this_combat = true;
    state.wander_to.reset();
    state.flee_to.reset();
    state.next_flee_plan_ms = 0;
    state.path.clear();
    awake_.insert(creature.guid());
    stop_swinging(creature, state);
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
    if (state.tmpl->stationary) return;
    if (!state.flee_to) {
        if (world_.now_ms() < state.next_flee_plan_ms) return;  // cornered: it looks again in a moment
        plan_flee(creature, state);
        if (!state.flee_to) return;
    }
    const auto step = walk_to(creature, state, state.flee_to->x, state.flee_to->y, state.tmpl->speed_run, dt, 0.2f);
    if (step != Step::moving || world_.now_ms() >= state.next_flee_plan_ms) state.flee_to.reset();
    if (step == Step::blocked) state.next_flee_plan_ms = world_.now_ms() + settings_.path_check_ms;
    else if (!state.flee_to) state.next_flee_plan_ms = 0;
}

// Straight away from it if there is room; if there is a wall, to one side, and
// more and more to it. With none of them clear, round the obstacle to the first
// place where it can stand.
void CreaturesService::plan_flee(Creature& creature, CreatureState& state) {
    constexpr float kRun = 7.0f;                // tiles
    constexpr std::uint32_t kReplanMs = 1'500;  // the other one moves too
    const Entity* from = world_.find_entity(state.flee_from);
    const Position away_from = from ? from->position : state.combat_start;
    const float dx = creature.position.x - away_from.x, dy = creature.position.y - away_from.y;
    const float away = std::hypot(dx, dy) < 0.01f ? 0.0f : std::atan2(dy, dx);
    const auto now = world_.now_ms();
    state.next_flee_plan_ms = now + settings_.path_check_ms;
    state.next_path_check_ms = 0;
    const auto* terrain = world_.services().get<ITerrain>();
    const auto map_id = creature.position.map_id;
    const TileWalkableFn walkable = [terrain, map_id](int x, int y) {
        return !terrain || terrain->is_walkable(map_id, static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f);
    };
    std::optional<Position> round;
    for (const float turn : {0.0f, 0.6f, -0.6f, 1.2f, -1.2f, 1.8f, -1.8f}) {
        Position to = creature.position;
        to.x += kRun * std::cos(away + turn);
        to.y += kRun * std::sin(away + turn);
        if (!walkable(static_cast<int>(std::floor(to.x)), static_cast<int>(std::floor(to.y)))) continue;
        if (segment_clear({creature.position.x, creature.position.y}, {to.x, to.y}, walkable)) {
            state.flee_to = to;
            state.next_flee_plan_ms = now + kReplanMs;
            return;
        }
        if (!round) round = to;
    }
    if (!round) return;
    state.flee_to = round;
    state.next_flee_plan_ms = now + kReplanMs;
}

// ---------------------------------------------------------------- evade ---

// R11: threat and tap gone, immune (is_evading), back home at x1.5.
void CreaturesService::evade(Creature& creature, CreatureState& state, const char* reason) {
    state.state = AiState::evade;
    state.target = {};
    state.wander_to.reset();
    state.path.clear();
    state.next_path_check_ms = 0;
    awake_.insert(creature.guid());
    if (auto* spells = world_.services().get<ISpells>(); spells && spells->is_casting(creature)) spells->interrupt_cast(creature);
    fights_.reset(creature.guid(), reason);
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

// If there is no way, it is put back.
CreaturesService::Step CreaturesService::step_home(Creature& creature, CreatureState& state, float speed, float dt) {
    if (state.tmpl->stationary) return Step::arrived;
    const auto step = walk_to(creature, state, state.home.x, state.home.y, speed, dt, 0.05f);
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
