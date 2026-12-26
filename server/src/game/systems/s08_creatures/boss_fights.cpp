#include "game/systems/s08_creatures/boss_fights.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"
#include "common/packet.hpp"
#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s06_spells.hpp"
#include "game/core/contracts/s07_death.hpp"
#include "game/core/contracts/s14_chat.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/core/contracts/s25_dungeons.hpp"
#include "game/systems/s08_creatures/creatures.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace tf::s08 {

using namespace script;

namespace {

constexpr std::uint32_t kLookMs = 250;
constexpr float kTau = 2.0f * std::numbers::pi_v<float>;
constexpr float kArenaMargin = 3.0f;  // tiles: stepping on the edge is not leaving

float centre_distance(const Position& a, const Position& b) { return std::hypot(a.x - b.x, a.y - b.y); }

}  // namespace

BossFights::BossFights(World& world, CreaturesService& creatures, std::uint64_t seed)
    : world_(world), creatures_(creatures), rng_(seed), zones_(world, seed + 1) {}

// ----------------------------------------------------- start and end ---

void BossFights::start(Creature& boss, CreatureState& state, const BossScript& script) {
    if (fights_.contains(boss.guid())) return;
    auto& slot = fights_[boss.guid()];
    slot = std::make_unique<Fight>();
    Fight& fight = *slot;
    fight.boss = boss.guid();
    fight.script = &script;
    fight.entry = boss.entry;
    fight.home = state.home;
    fight.started_ms = fight.phase_started_ms = world_.now_ms();
    fight.health_used.resize(script.phases.size(), false);
    state.in_script = true;
    state.phase = &script.phases.front();
    metrics().increment("boss.fights");
    look_for_players(fight, boss);
    log::info("boss.fight_started", {{"entry", boss.entry}, {"map", boss.position.map_id}, {"players", fight.players.size()}});
    queue(fight, script.on_start, 0);
    start_timers(fight, script.timers, 0);
    queue(fight, script.phases.front().on_enter, fight.phase_serial);
    start_timers(fight, script.phases.front().timers, fight.phase_serial);
}

void BossFights::won(ObjectGuid boss) { end(boss, EncounterState::ENCOUNTER_WON, "KILLED"); }

void BossFights::reset(ObjectGuid boss, const char* reason) { end(boss, EncounterState::ENCOUNTER_RESET, reason); }

void BossFights::end(ObjectGuid boss_guid, EncounterState how, const char* reason) {
    auto it = fights_.find(boss_guid);
    if (it == fights_.end()) return;
    finished_.push_back(std::move(it->second));
    fights_.erase(it);
    Fight& fight = *finished_.back();
    fight.over = true;

    zones_.remove_of(boss_guid);
    for (const auto& summoned : fight.summons) {
        // A corpse stays for its loot if they won.
        if (how == EncounterState::ENCOUNTER_WON && creatures_.is_corpse(summoned.guid)) continue;
        creatures_.despawn(summoned.guid);
    }
    const auto elapsed = static_cast<std::int64_t>(world_.now_ms() - fight.started_ms);
    Creature* boss = world_.find_creature(boss_guid);
    if (boss) {
        if (auto* state = creatures_.state_of(*boss)) state->leave_script();
        if (auto* spells = world_.services().get<ISpells>()) {
            if (fight.shield && fight.shield->aura != 0) spells->remove_aura(*boss, fight.shield->aura);
            if (fight.enrage_aura != 0) spells->remove_aura(*boss, fight.enrage_aura);
        }
        const auto& words = how == EncounterState::ENCOUNTER_WON ? fight.script->on_death : fight.script->on_reset;
        for (const auto& text : words) say(*boss, text, true);
    }
    send_state(fight, how);
    const auto& phase = fight.script->phases[fight.phase].id;
    if (how == EncounterState::ENCOUNTER_WON) {
        metrics().increment("boss.kills");
        log::info("boss.killed", {{"entry", fight.entry}, {"map", fight.home.map_id}, {"duration_ms", elapsed},
                                  {"players", fight.audience.size()}, {"phase", phase}});
    } else {
        metrics().increment("boss.resets");
        log::info("boss.reset", {{"entry", fight.entry}, {"map", fight.home.map_id}, {"duration_ms", elapsed},
                                 {"players", fight.audience.size()}, {"phase", phase}, {"reason", reason}});
    }
}

// --------------------------------------------------------------- update ---

void BossFights::update(std::chrono::milliseconds elapsed) {
    finished_.clear();
    std::vector<Fight*> running;  // pointers: they stay valid until the next update
    running.reserve(fights_.size());
    for (const auto& [guid, fight] : fights_) running.push_back(fight.get());
    for (Fight* fight : running) {
        Creature* boss = world_.find_creature(fight->boss);
        if (fight->over) continue;
        if (!boss) {
            reset(fight->boss, "GONE");
            continue;
        }
        if (world_.now_ms() >= fight->next_look_ms) look_for_players(*fight, *boss);
        check_shield(*fight, *boss);
        check_phase(*fight, *boss);
        run_timers(*fight);
        run_pending(*fight);
        run_casts(*fight);
        run_areas(*fight);
    }
    zones_.update(elapsed);
}

void BossFights::on_entered_world(ObjectGuid player) {
    for (auto& [guid, fight] : fights_) fight->audience.erase(player.raw);
}

std::vector<Player*> BossFights::participants(ObjectGuid boss) const {
    std::vector<Player*> out;
    auto it = fights_.find(boss);
    if (it == fights_.end()) return out;
    for (const auto guid : it->second->players) {
        if (Player* player = world_.find_player(guid)) out.push_back(player);
    }
    return out;
}

// Everybody alive in the arena that the boss may attack takes part. In a copy
// they are all in combat from the start: if the one it is after falls, it goes
// for the next one.
void BossFights::look_for_players(Fight& fight, Creature& boss) {
    fight.next_look_ms = world_.now_ms() + kLookMs;
    auto* visibility = world_.services().get<IVisibility>();
    auto* combat = world_.services().get<ICombat>();
    const auto* stats = world_.services().get<IUnitStats>();
    const auto* death = world_.services().get<IDeath>();
    if (!visibility) return;
    fight.players.clear();
    for (Player* player : visibility->players_near(fight.home, fight.script->arena_radius)) {
        if ((stats && !stats->is_alive(*player)) || (death && death->is_ghost(*player))) continue;
        if (combat && !combat->can_attack(boss, *player)) continue;
        fight.players.push_back(player->guid());
        if (!fight.audience.insert(player->guid().raw).second) continue;
        if (combat && is_instance_map(boss.position.map_id)) combat->add_threat(boss, *player, 0.0f);
        send_state(fight, EncounterState::ENCOUNTER_START, player->guid());
    }
    if (!combat) return;
    for (const auto guid : combat->threat_list(boss)) {  // whoever runs away is out of the fight
        const Entity* unit = world_.find_entity(guid);
        if (!unit || unit->position.map_id != fight.home.map_id ||
            centre_distance(unit->position, fight.home) > fight.script->arena_radius + kArenaMargin) {
            combat->remove_threat(boss, guid);
        }
    }
}

// ---------------------------------------------------------------- phases ---

void BossFights::check_phase(Fight& fight, Creature& boss) {
    const auto& phases = fight.script->phases;
    // By health: each one once. A big hit may skip some: the deepest one counts.
    if (const auto* stats = world_.services().get<IUnitStats>()) {
        const float max = static_cast<float>(std::max<std::uint32_t>(1, stats->max_health(boss)));
        const float pct = 100.0f * static_cast<float>(stats->health(boss)) / max;
        std::optional<std::size_t> reached;
        for (std::size_t i = 0; i < phases.size(); ++i) {
            if (phases[i].health_below_pct == 0 || fight.health_used[i] || pct > static_cast<float>(phases[i].health_below_pct)) continue;
            fight.health_used[i] = true;
            if (!reached || phases[i].health_below_pct < phases[*reached].health_below_pct) reached = i;
        }
        if (reached) {
            enter_phase(fight, boss, *reached);
            return;
        }
    }
    const Phase& now = phases[fight.phase];
    if (now.duration_ms != 0 && world_.now_ms() >= fight.phase_started_ms + now.duration_ms) enter_phase(fight, boss, now.next);
}

void BossFights::enter_phase(Fight& fight, Creature& boss, std::size_t index) {
    const std::uint32_t old = fight.phase_serial;
    zones_.remove_phase(fight.boss, old);
    const auto of_old = [&](const auto& run) { return run.phase == old; };
    std::erase_if(fight.timers, of_old);
    std::erase_if(fight.pending, of_old);
    std::erase_if(fight.casts, of_old);
    std::erase_if(fight.areas, of_old);

    fight.phase = index;
    ++fight.phase_serial;
    fight.phase_started_ms = world_.now_ms();
    const Phase& phase = fight.script->phases[index];
    if (auto* state = creatures_.state_of(boss)) state->phase = &phase;
    metrics().increment("boss.phases");
    log::info("boss.phase", {{"entry", fight.entry}, {"phase", phase.id},
                             {"elapsed_ms", static_cast<std::int64_t>(world_.now_ms() - fight.started_ms)}});
    send_state(fight, EncounterState::ENCOUNTER_PHASE);
    queue(fight, phase.on_enter, fight.phase_serial);
    start_timers(fight, phase.timers, fight.phase_serial);
}

void BossFights::start_timers(Fight& fight, const std::vector<Timer>& timers, std::uint32_t phase) {
    for (const auto& timer : timers) fight.timers.push_back({&timer, world_.now_ms() + timer.at_ms, 0, phase});
}

void BossFights::queue(Fight& fight, const std::vector<Action>& actions, std::uint32_t phase) {
    for (const auto& action : actions) {
        fight.pending.push_back({&action, world_.now_ms() + action.delay_ms, action.keep ? 0 : phase});
    }
}

void BossFights::run_timers(Fight& fight) {
    const auto now = world_.now_ms();
    for (auto& run : fight.timers) {
        if (run.next_ms > now) continue;
        ++run.fired;
        const bool again = run.timer->every_ms != 0 && (run.timer->times == 0 || run.fired < run.timer->times);
        run.next_ms = again ? run.next_ms + run.timer->every_ms : ~0ull;
        queue(fight, run.timer->actions, run.phase);
    }
    std::erase_if(fight.timers, [](const TimerRun& run) { return run.next_ms == ~0ull; });
}

// --------------------------------------------------------------- actions ---

// Only what is due when it starts: what an action queues runs on the next tick.
void BossFights::run_pending(Fight& fight) {
    const auto now = world_.now_ms();
    std::vector<Pending> due;
    std::erase_if(fight.pending, [&](const Pending& p) {
        if (p.due_ms > now) return false;
        due.push_back(p);
        return true;
    });
    std::stable_sort(due.begin(), due.end(), [](const Pending& a, const Pending& b) { return a.due_ms < b.due_ms; });
    for (const auto& pending : due) {
        Creature* boss = world_.find_creature(fight.boss);
        if (fight.over || !boss) return;
        // Another action of this tick may have closed the phase this one belongs to.
        if (pending.phase != 0 && pending.phase != fight.phase_serial) continue;
        run(fight, *boss, pending);
    }
}

void BossFights::run(Fight& fight, Creature& boss, const Pending& pending) {
    const Action& action = *pending.action;
    auto* state = creatures_.state_of(boss);
    auto* spells = world_.services().get<ISpells>();
    switch (action.type) {
        case ActionType::cast: fight.casts.push_back({&action, world_.now_ms() + action.wait_ms, pending.phase}); break;
        case ActionType::summon: summon(fight, boss, action); break;
        case ActionType::say: say(boss, action.text, action.yell); break;
        case ActionType::zone:
        case ActionType::push: start_area(fight, boss, pending); break;
        case ActionType::hazard_map: start_hazard(fight, boss, pending); break;
        case ActionType::set_phase: enter_phase(fight, boss, action.phase); break;
        case ActionType::shield_until_dead:
            if (living(fight, action.group) == 0) break;  // nobody to kill: no shield
            if (fight.shield && fight.shield->aura != 0 && spells) spells->remove_aura(boss, fight.shield->aura);
            fight.shield = Shield{action.group, action.aura};
            state->damage_taken = action.damage_taken_pct / 100.0f;
            if (spells && action.aura != 0) spells->apply_aura(boss, action.aura, boss.guid());
            log::info("boss.shield", {{"entry", fight.entry}, {"up", true}});
            break;
        case ActionType::enrage:
            state->script_damage = 1.0f + action.damage_pct / 100.0f;
            state->script_haste = 1.0f + action.haste_pct / 100.0f;
            if (spells && action.aura != 0) {
                fight.enrage_aura = action.aura;
                spells->apply_aura(boss, action.aura, boss.guid());
            }
            log::info("boss.enrage", {{"entry", fight.entry},
                                      {"elapsed_ms", static_cast<std::int64_t>(world_.now_ms() - fight.started_ms)}});
            break;
    }
}

// A cast waits its turn (another one in progress, out of range...) for a while.
void BossFights::run_casts(Fight& fight) {
    const auto now = world_.now_ms();
    for (std::size_t i = 0; i < fight.casts.size();) {
        Creature* boss = world_.find_creature(fight.boss);
        auto* state = boss ? creatures_.state_of(*boss) : nullptr;
        if (fight.over || !state) return;
        const CastRun run = fight.casts[i];
        const bool done = creatures_.cast_at(*boss, *state, run.action->spell_id, run.action->target);
        if (!done && now >= run.until_ms) metrics().increment("boss.casts_missed");
        if (fight.over) return;
        if (done || now >= run.until_ms) fight.casts.erase(fight.casts.begin() + static_cast<std::ptrdiff_t>(i));
        else ++i;
    }
}

void BossFights::summon(Fight& fight, Creature& boss, const Action& action) {
    const auto* state = creatures_.state_of(boss);
    auto* terrain = world_.services().get<ITerrain>();
    for (Position at : places(fight, boss, action)) {
        if (action.max_alive != 0 && living(fight, action.group) >= action.max_alive) return;
        if (terrain && !terrain->is_walkable(at.map_id, at.x, at.y)) {
            if (const auto near = terrain->find_walkable_near(at.map_id, at.x, at.y, 4.0f)) at = *near;
        }
        SpawnRequest request;
        request.entry = action.entry;
        request.position = at;
        request.level = action.level;
        request.health_mult = state->health_mult;
        request.damage_mult = state->damage_mult;
        const Player* prey = random_player(fight);
        const Creature* added = creatures_.summon(request, fight.boss, prey);
        if (added) fight.summons.push_back({action.group, added->guid()});
        else problem(fight, action, "nobody can stand there");
    }
}

std::size_t BossFights::living(const Fight& fight, const std::string& group) const {
    return static_cast<std::size_t>(std::count_if(fight.summons.begin(), fight.summons.end(), [&](const Summoned& s) {
        return (group.empty() || s.group == group) && world_.find_creature(s.guid) && !creatures_.is_corpse(s.guid);
    }));
}

void BossFights::check_shield(Fight& fight, Creature& boss) {
    if (!fight.shield || living(fight, fight.shield->group) > 0) return;
    if (auto* state = creatures_.state_of(boss)) state->damage_taken = 1.0f;
    if (auto* spells = world_.services().get<ISpells>(); spells && fight.shield->aura != 0) spells->remove_aura(boss, fight.shield->aura);
    fight.shield.reset();
    log::info("boss.shield", {{"entry", fight.entry}, {"up", false}});
}

void BossFights::say(const Creature& boss, const std::string& text, bool yell) {
    if (auto* chat = world_.services().get<IChat>()) chat->creature_say(boss, creatures_.info(boss.entry)->name, text, yell);
}

// ----------------------------------------------------------------- areas ---

void BossFights::start_area(Fight& fight, Creature& boss, const Pending& pending) {
    const Zone& zone = pending.action->zone;
    const auto centres = places(fight, boss, *pending.action);
    if (centres.empty()) return;  // each_player with nobody left, or a mark that does not exist
    AreaRun run;
    run.action = pending.action;
    run.phase = pending.phase;
    run.next_ms = world_.now_ms();
    run.origin_x = centres.front().x;
    run.origin_y = centres.front().y;
    if (zone.shape) {
        for (const auto& at : centres) {
            GroundArea area{*zone.shape, at.x, at.y, zone.size_a, zone.size_b, 0.0f, {}};
            if (*zone.shape != GroundShape::GROUND_CIRCLE && *zone.shape != GroundShape::GROUND_RING) {
                area.angle = direction(fight, boss, zone.angle, at.x, at.y);
            }
            for (std::uint8_t arm = 0; arm < zone.arms; ++arm) {
                run.areas.push_back(area);
                area.angle += kTau / static_cast<float>(zone.arms);
            }
        }
    }
    if (zone.push) run.push_angle = direction(fight, boss, zone.push->direction, centres.front().x, centres.front().y);
    if (step_area(fight, run)) fight.areas.push_back(std::move(run));
}

void BossFights::start_hazard(Fight& fight, Creature& boss, const Pending& pending) {
    const HazardMap& map = pending.action->hazard;
    const auto centres = places(fight, boss, *pending.action);
    for (const auto& at : centres) {
        AreaRun run;
        run.action = pending.action;
        run.phase = pending.phase;
        run.next_ms = world_.now_ms();
        run.origin_x = at.x;
        run.origin_y = at.y;
        run.tile_x = static_cast<int>(std::floor(at.x));
        run.tile_y = static_cast<int>(std::floor(at.y));
        if (map.centred) {
            run.tile_x -= map.width / 2;
            run.tile_y -= map.height / 2;
        }
        if (step_area(fight, run)) fight.areas.push_back(std::move(run));
    }
}

void BossFights::run_areas(Fight& fight) {
    const auto now = world_.now_ms();
    std::erase_if(fight.areas, [&](AreaRun& run) {
        while (run.next_ms <= now) {
            if (!step_area(fight, run)) return true;
        }
        return false;
    });
}

bool BossFights::step_area(Fight& fight, AreaRun& run) {
    const Action& action = *run.action;
    const Zone& data = action.zone;
    GroundZone zone;
    zone.caster = fight.boss;
    zone.map_id = fight.home.map_id;
    zone.arena_x = fight.home.x;
    zone.arena_y = fight.home.y;
    zone.arena_radius = fight.script->arena_radius;
    zone.style = data.style;
    zone.safe = data.safe;
    zone.warn_ms = data.warn_ms;
    zone.active_ms = data.active_ms;
    zone.tick_ms = data.tick_ms;
    zone.until_reset = data.until_reset;
    zone.hit = data.hit;
    zone.phase = run.phase;
    zone.origin_x = run.origin_x;
    zone.origin_y = run.origin_y;
    if (data.push) {
        zone.push_speed = data.push->speed;
        zone.push_way = data.push->way;
        zone.push_angle = run.push_angle;
    }

    const std::uint32_t step = run.step++;
    if (action.type != ActionType::hazard_map) {
        zone.areas = run.areas;
        const auto k = static_cast<float>(step);
        for (auto& area : zone.areas) {
            area.angle = std::remainder(area.angle + k * data.step_angle, kTau);
            area.x += k * data.step_dx;
            area.y += k * data.step_dy;
            area.size_a += k * data.step_grow;
            if (area.shape == GroundShape::GROUND_RING) area.size_b += k * data.step_grow;
        }
        zones_.add(std::move(zone));
        run.next_ms += data.step_ms;
        return run.step < data.steps;
    }

    const HazardMap& map = action.hazard;
    const auto frames = static_cast<std::uint32_t>(map.frames.size());
    const std::uint32_t round = map.mode == HazardMap::Mode::ping_pong && frames > 1 ? 2 * frames - 2 : frames;
    std::uint32_t frame = step % round;
    if (frame >= frames) frame = round - frame;  // on the way back
    const auto* terrain = world_.services().get<ITerrain>();
    GroundArea area{GroundShape::GROUND_TILES, 0, 0, 0, 0, 0, {}};
    area.x = static_cast<float>(run.tile_x) + static_cast<float>(map.width) / 2.0f;
    area.y = static_cast<float>(run.tile_y) + static_cast<float>(map.height) / 2.0f;
    for (const auto& tile : map.frames[frame]) {
        const int x = run.tile_x + tile.x, y = run.tile_y + tile.y;
        // The drawing may go over the walls of the room.
        if (terrain && !terrain->is_walkable(zone.map_id, static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f)) continue;
        area.tiles.emplace_back(x, y);
    }
    if (!area.tiles.empty()) zone.areas.push_back(std::move(area));
    // A drawing without safe tiles hits everybody; one without dangerous ones, nobody.
    if (!zone.areas.empty() || zone.safe) zones_.add(std::move(zone));
    run.next_ms += map.step_ms;
    if (map.mode == HazardMap::Mode::once) return run.step < frames;
    return map.times == 0 || run.step < map.times * round;
}

// ---------------------------------------------------- places, directions ---

const Player* BossFights::random_player(const Fight& fight) {
    if (fight.players.empty()) return nullptr;
    const auto pick = std::uniform_int_distribution<std::size_t>(0, fight.players.size() - 1)(rng_);
    return world_.find_player(fight.players[pick]);
}

std::vector<Position> BossFights::places(Fight& fight, Creature& boss, const Action& action) {
    const auto* terrain = world_.services().get<ITerrain>();
    const auto* state = creatures_.state_of(boss);
    std::vector<Position> out;
    for (const Place& place : action.zone.at) {
        std::vector<Position> bases;
        const auto at_unit = [&](const Entity* unit) { bases.push_back(unit ? unit->position : boss.position); };
        switch (place.from) {
            case Place::From::boss: bases.push_back(boss.position); break;
            case Place::From::home: bases.push_back(fight.home); break;
            case Place::From::victim: at_unit(world_.find_entity(state->target)); break;
            case Place::From::random_player: at_unit(random_player(fight)); break;
            case Place::From::farthest_player: {
                const Player* farthest = nullptr;
                for (const Player* p : participants(fight.boss)) {
                    if (!farthest || centre_distance(p->position, boss.position) > centre_distance(farthest->position, boss.position)) farthest = p;
                }
                at_unit(farthest);
                break;
            }
            case Place::From::each_player:
                for (const Player* p : participants(fight.boss)) bases.push_back(p->position);
                break;
            case Place::From::mark: {
                const std::string key = is_instance_map(fight.home.map_id) ? "" : place.place.empty() ? fight.script->place : place.place;
                const auto mark = terrain ? terrain->mark(key, place.mark, fight.home.map_id) : std::nullopt;
                if (mark) bases.push_back(*mark);
                else problem(fight, action, "there is no mark '" + place.mark + "'" + (key.empty() ? "" : " in " + key));
                break;
            }
            case Place::From::absolute: bases.push_back({fight.home.map_id, place.x, place.y, Facing::south}); break;
        }
        for (Position base : bases) {
            base.map_id = fight.home.map_id;
            base.x += place.dx;
            base.y += place.dy;
            for (std::uint8_t i = 0; i < place.count; ++i) {
                Position at = base;
                const float turn = place.scatter > 0 ? 0.0f : kTau * static_cast<float>(i) / static_cast<float>(place.count);
                at.x += place.distance * std::cos(place.angle + turn);
                at.y += place.distance * std::sin(place.angle + turn);
                const Position centre = at;
                for (int attempt = 0; place.scatter > 0 && attempt < 8; ++attempt) {
                    const float angle = std::uniform_real_distribution<float>(0.0f, kTau)(rng_);
                    // The square root spreads them evenly over the circle.
                    const float far = place.scatter * std::sqrt(std::uniform_real_distribution<float>(0.0f, 1.0f)(rng_));
                    at.x = centre.x + far * std::cos(angle);
                    at.y = centre.y + far * std::sin(angle);
                    if (!terrain || terrain->is_walkable(at.map_id, at.x, at.y)) break;
                    at = centre;
                }
                out.push_back(at);
            }
        }
    }
    return out;
}

float BossFights::direction(Fight& fight, const Creature& boss, const Angle& angle, float from_x, float from_y) {
    const Entity* towards = nullptr;
    switch (angle.to) {
        case Angle::To::fixed: return angle.offset;
        case Angle::To::random: return std::uniform_real_distribution<float>(0.0f, kTau)(rng_);
        case Angle::To::random_player: towards = random_player(fight); break;
        case Angle::To::victim: towards = world_.find_entity(creatures_.state_of(boss)->target); break;
    }
    if (!towards) return angle.offset;
    return std::atan2(towards->position.y - from_y, towards->position.x - from_x) + angle.offset;
}

// --------------------------------------------------------------- telling ---

void BossFights::send_state(const Fight& fight, EncounterState state, ObjectGuid only) {
    Packet packet{Opcode::SMSG_ENCOUNTER, {}};
    packet.payload.write_u64(fight.boss.raw);
    packet.payload.write_u32(fight.entry);
    packet.payload.write_u8(static_cast<std::uint8_t>(state));
    packet.payload.write_u8(static_cast<std::uint8_t>(fight.phase + 1));  // the first one is 1
    packet.payload.write_u32(static_cast<std::uint32_t>(world_.now_ms() - fight.started_ms));
    for (const auto raw : fight.audience) {
        if (!only.empty() && raw != only.raw) continue;
        const Player* player = world_.find_player(ObjectGuid{raw});
        if (player && player->position.map_id == fight.home.map_id) world_.send_to(*player, packet);
    }
}

// What can only be seen with a world around: once per fight and action.
void BossFights::problem(Fight& fight, const Action& action, const std::string& what) {
    if (!fight.problems.insert(action.where).second) return;
    log::error("boss.script_problem", {{"script", fight.script->key}, {"where", action.where}, {"problem", what}});
}

}  // namespace tf::s08
