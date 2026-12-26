// Spawning, spawn points, respawn and corpses (docs/sistemas/08-criaturas-y-pnj.md,
// decisions 1-9 and 25, R2-R8 and R22).
#include "game/systems/s08_creatures/creatures.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s12_loot.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <numbers>
#include <set>
#include <utility>

namespace tf::s08 {

std::uint64_t mix_hash(std::uint64_t a, std::uint64_t b) {
    std::uint64_t z = a ^ (b + 0x9E37'79B9'7F4A'7C15ull + (a << 6) + (a >> 2));
    z = (z ^ (z >> 30)) * 0xBF58'476D'1CE4'E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D0'49BB'1331'11EBull;
    return z ^ (z >> 31);
}

namespace {

Faction player_faction_of(CreatureFactionCode code) {
    switch (code) {
        case CreatureFactionCode::seal: return Faction::seal;
        case CreatureFactionCode::veil: return Faction::veil;
        default: return Faction::none;
    }
}

float centre_distance(float ax, float ay, float bx, float by) { return std::hypot(ax - bx, ay - by); }

}  // namespace

CreaturesService::CreaturesService(World& world, CreatureData data, Settings settings)
    : world_(world), data_(std::move(data)), settings_(settings), rng_(settings.seed),
      paths_(settings.path_max_nodes, settings.path_nodes_per_tick), fights_(world, *this, settings.seed + 1) {}

// ------------------------------------------------------------ ICreatures ---

const CreatureInfo* CreaturesService::info(std::uint32_t entry) const {
    const auto* tmpl = data_.find(entry);
    return tmpl ? &tmpl->info : nullptr;
}

Creature* CreaturesService::spawn(std::uint32_t entry, const Position& position) {
    const auto* tmpl = data_.find(entry);
    if (!tmpl) {
        log::warn("creature.spawn_unknown_entry", {{"entry", entry}});
        return nullptr;
    }
    return spawn_instance(*tmpl, position, roll_level(tmpl->info.min_level, tmpl->info.max_level), nullptr);
}

Creature* CreaturesService::spawn_at(const SpawnRequest& request) {
    const auto* tmpl = data_.find(request.entry);
    if (!tmpl) {
        log::warn("creature.spawn_unknown_entry", {{"entry", request.entry}});
        return nullptr;
    }
    const auto& at = request.position;
    if (const auto* terrain = world_.services().get<ITerrain>(); terrain && !terrain->is_walkable(at.map_id, at.x, at.y)) {
        log::warn("creature.spawn_blocked", {{"entry", request.entry}, {"map", at.map_id}, {"x", at.x}, {"y", at.y}});
        return nullptr;
    }
    const auto level = request.level != 0 ? request.level : roll_level(tmpl->info.min_level, tmpl->info.max_level);
    Creature* creature = spawn_instance(*tmpl, at, level, nullptr, request.health_mult, request.damage_mult);
    if (request.pack_id != 0) join_pack(*creature, {true, at.map_id, request.pack_id});
    if (!request.patrol.stops.empty()) {
        auto& state = *state_of(*creature);
        state.patrol = std::make_shared<const PatrolRoute>(request.patrol);
        state.movement = MovementType::patrol;
    }
    return creature;
}

Creature* CreaturesService::summon(const SpawnRequest& request, ObjectGuid boss, const Player* prey) {
    Creature* creature = spawn_at(request);
    if (!creature) return nullptr;
    auto& state = *state_of(*creature);
    state.summoner = boss;
    if (prey) {
        if (Player* target = world_.find_player(prey->guid())) start_combat(*creature, state, *target, false);
    }
    return creature;
}

void CreaturesService::despawn_map(std::uint32_t map_id) {
    std::vector<ObjectGuid> guids;
    for (const auto guid : managed_) {
        const Creature* creature = world_.find_creature(guid);
        if (creature && creature->position.map_id == map_id) guids.push_back(guid);
    }
    for (const auto guid : guids) remove_creature(guid, false);
    // Nothing of it may come back.
    if (std::erase_if(points_, [&](const SpawnPoint& p) { return p.position.map_id == map_id; }) == 0) return;
    point_index_.clear();
    for (std::size_t i = 0; i < points_.size(); ++i) point_index_[points_[i].spawn_id] = i;
}

bool CreaturesService::in_combat(const Creature& creature) const {
    const auto* state = state_of(creature);
    return state && (state->state == AiState::combat || state->state == AiState::flee);
}

float CreaturesService::spell_damage_multiplier(const Creature& creature) const {
    const auto* state = state_of(creature);
    return state ? state->damage_mult * state->script_damage : 1.0f;
}

float CreaturesService::damage_taken_multiplier(const Creature& creature) const {
    const auto* state = state_of(creature);
    return state ? state->damage_taken : 1.0f;
}

std::uint32_t CreaturesService::immune_mechanics(const Creature& creature) const {
    const auto* tmpl = data_.find(creature.entry);
    if (!tmpl) return 0;
    return tmpl->immune.value_or(data_.rank(tmpl->info.rank).immune);
}

void CreaturesService::join_pack(Creature& creature, const PackKey& pack) {
    auto& state = *state_of(creature);
    if (auto old = packs_.find(state.pack); old != packs_.end()) {
        std::erase(old->second, creature.guid());
        if (old->second.empty()) packs_.erase(old);
    }
    state.pack = pack;
    if (pack.pack_id != 0) packs_[pack].push_back(creature.guid());
}

void CreaturesService::wake(ObjectGuid creature) {
    if (!managed_.contains(creature) || !awake_.insert(creature).second) return;
    // The ones that wake up together do not look around on the same tick (R24).
    if (Creature* c = world_.find_creature(creature)) {
        state_of(*c)->next_aggro_check_ms = world_.now_ms() + settings_.aggro_check_ms * (creature.counter() % 5) / 5;
    }
}

void CreaturesService::despawn(ObjectGuid creature) { remove_creature(creature, true); }

bool CreaturesService::has_npc_flag(const Creature& creature, NpcFlag flag) const {
    const auto* tmpl = data_.find(creature.entry);
    return tmpl && (tmpl->info.npc_flags & static_cast<std::uint32_t>(flag)) != 0;
}

// Melee swing: base damage of the level x template x rank, scaled by the
// attack time (slow hitters hit harder, like creature_classlevelstats).
CreatureAttack CreaturesService::attack_info(const Creature& creature) const {
    CreatureAttack attack;
    const auto* tmpl = data_.find(creature.entry);
    if (!tmpl) return attack;
    const auto [low, high] = data_.base_damage(creature.level);
    const float scale = tmpl->damage_mod * data_.rank(tmpl->info.rank).damage_mult *
                        static_cast<float>(tmpl->base_attack_ms) / 2000.0f * spell_damage_multiplier(creature);
    attack.min_damage = std::max<std::uint32_t>(1, static_cast<std::uint32_t>(std::lround(low * scale)));
    attack.max_damage = std::max(attack.min_damage, static_cast<std::uint32_t>(std::lround(high * scale)));
    attack.attack_time_ms = tmpl->base_attack_ms;
    if (const auto* state = state_of(creature)) {  // an enraged boss (scripts)
        attack.attack_time_ms = static_cast<std::uint32_t>(static_cast<float>(attack.attack_time_ms) / state->script_haste);
    }
    attack.school = static_cast<std::uint8_t>(tmpl->damage_school);
    return attack;
}

bool CreaturesService::is_evading(const Creature& creature) const {
    const auto* state = state_of(creature);
    return state && state->state == AiState::evade;
}

void CreaturesService::corpse_looted(ObjectGuid creature) {
    Creature* c = world_.find_creature(creature);
    auto* state = c ? state_of(*c) : nullptr;
    if (!state || state->state != AiState::dead) return;
    state->corpse_until_ms = std::min(state->corpse_until_ms, world_.now_ms() + settings_.looted_corpse_ms);
}

bool CreaturesService::is_corpse(ObjectGuid creature) const {
    Creature* c = world_.find_creature(creature);
    const auto* state = c ? state_of(*c) : nullptr;
    return state && state->state == AiState::dead;
}

CreatureState* CreaturesService::state_of(const Creature& creature) const {
    return const_cast<Creature&>(creature).get<CreatureState>();
}

// -------------------------------------------------------------- spawning ---

std::uint8_t CreaturesService::roll_level(std::uint8_t low, std::uint8_t high) {
    if (high <= low) return low;
    return static_cast<std::uint8_t>(std::uniform_int_distribution<int>(low, high)(rng_));
}

// R5 / S5: in the world, with stats (03), visible (21 listens to EntitySpawned).
Creature* CreaturesService::spawn_instance(const CreatureTemplate& tmpl, const Position& position, std::uint8_t level,
                                           SpawnPoint* point, float health_mult, float damage_mult) {
    auto creature = std::make_unique<Creature>(ObjectGuid::make(GuidType::creature, world_.next_counter(GuidType::creature)));
    creature->entry = tmpl.info.entry;
    creature->level = level;
    creature->faction = player_faction_of(tmpl.faction_code());
    creature->position = position;
    creature->radius = tmpl.info.combat_radius;

    auto& state = creature->add<CreatureState>();
    state.tmpl = &tmpl;
    state.home = position;
    state.movement = point ? point->movement : tmpl.movement_type;
    state.wander_radius = point && point->wander_radius > 0 ? point->wander_radius : tmpl.wander_radius;
    if (state.movement == MovementType::wander && state.wander_radius <= 0) state.movement = MovementType::idle;
    state.spawn_id = point ? point->spawn_id : 0;
    state.health_mult = health_mult;
    state.damage_mult = damage_mult;
    if (point) state.patrol = point->patrol;
    if (state.patrol) state.movement = MovementType::patrol;
    state.next_wander_ms = world_.now_ms() + std::uniform_int_distribution<std::uint32_t>(1000, 8000)(rng_);
    state.seen_ms = world_.now_ms();
    state.next_aggro_check_ms = world_.now_ms() + settings_.aggro_check_ms * (creature->guid().counter() % 5) / 5;

    Creature& added = world_.add_creature(std::move(creature));
    if (auto* stats = world_.services().get<IUnitStats>()) {
        stats->init_creature(added, level, tmpl.info.rank,
                             CreatureStatMods{tmpl.health_mod * health_mult, tmpl.mana_mod, tmpl.armor_mod, tmpl.regen_health});
    }
    managed_.insert(added.guid());
    awake_.insert(added.guid());
    if (point) {
        if (point->pack_id != 0) join_pack(added, {false, 0, point->pack_id});
        point->alive = added.guid();
        point->respawn_at_ms = 0;
        point->delays = 0;
    }
    metrics().increment("creatures.spawned");
    if (tmpl.info.rank == 2 || tmpl.info.rank == 4) {
        log::info("creature.rare_spawned", {{"map", position.map_id}, {"spawn_id", state.spawn_id}, {"entry", tmpl.info.entry}});
    }
    world_.events().publish(EntitySpawned{added.guid()});
    return &added;
}

// Takes a creature (alive or corpse) out of the world. A creature of a spawn
// point comes back after its timer (counted from now if it had not died).
void CreaturesService::remove_creature(ObjectGuid guid, bool schedule_respawn) {
    Creature* creature = world_.find_creature(guid);
    if (!creature || !managed_.contains(guid)) return;
    fights_.reset(guid, "DESPAWNED");
    auto* state = state_of(*creature);
    if (state) join_pack(*creature, {});
    if (state && state->spawn_id != 0) {
        if (SpawnPoint* point = point_of(state->spawn_id)) {
            point->alive = {};
            if (schedule_respawn && point->respawn_at_ms == 0) {
                point->respawn_at_ms = world_.now_ms() + 1000ull * respawn_secs_for(*point, *state->tmpl);
            }
            if (point->respawn_at_ms != 0) schedule(*point);
        }
    }
    world_.events().publish(EntityDespawned{guid});
    managed_.erase(guid);
    awake_.erase(guid);
    world_.remove_creature(guid);
}

// ------------------------------------------------------- spawn points ---

namespace {

struct Anchor {
    std::uint32_t map_id = 0;
    float x = 0.0f, y = 0.0f;
    std::uint64_t key = 0;  // poi_id, or something else that never changes (0 for a fixed point)
    std::string place;      // whose marks it uses (22)
    std::uint32_t region_id = 0;  // zone anchors: stay in this region
};

// Content that points at nothing is a mistake of the data: say it once, loud.
void anchor_missing(std::set<std::string>& told, const std::string& what) {
    if (!told.insert(what).second) return;
    log::error("creature.anchor_missing", {{"anchor", what}});
    metrics().increment("creature_anchor_missing_total");
}

std::vector<Anchor> resolve_anchors(const SpawnAnchor& anchor, const ITerrain* terrain, std::uint32_t world_map,
                                    std::set<std::string>& missing) {
    std::vector<Anchor> out;
    if (!anchor.poi && anchor.zone == 0 && anchor.place.empty()) {
        out.push_back({anchor.map_id, anchor.x, anchor.y, 0, {}});
        return out;
    }
    if (!terrain) return out;
    if (!anchor.place.empty()) {
        const auto place = terrain->place(anchor.place);
        const auto at = place && !anchor.mark.empty() ? terrain->mark(anchor.place, anchor.mark) : std::nullopt;
        if (!place || (!anchor.mark.empty() && !at)) {
            anchor_missing(missing, anchor.place + (anchor.mark.empty() ? "" : "/" + anchor.mark));
        } else {
            out.push_back({place->map_id, at ? at->x : place->x, at ? at->y : place->y, place->poi_id, anchor.place});
        }
        return out;
    }
    if (anchor.zone != 0) {
        for (const auto& region : terrain->regions(world_map)) {
            if (!region.land || region.zone_id != anchor.zone) continue;
            if (!anchor.regions.empty() &&
                std::find(anchor.regions.begin(), anchor.regions.end(), region.region_id) == anchor.regions.end()) continue;
            out.push_back({region.map_id, region.center_x, region.center_y, (1ull << 40) + region.region_id, {}, region.region_id});
        }
        if (out.empty()) anchor_missing(missing, "zone " + std::to_string(anchor.zone));
        return out;
    }
    for (const auto& poi : terrain->points_of_interest(world_map, *anchor.poi)) {
        if (anchor.faction && poi.faction != *anchor.faction) continue;
        Anchor found{poi.map_id, poi.x, poi.y, poi.poi_id, poi.key};
        if (!anchor.mark.empty()) {
            if (const auto at = terrain->mark(poi.key, anchor.mark)) {
                found.x = at->x;
                found.y = at->y;
            } else {  // the centre of the place is better than no banker at all
                anchor_missing(missing, (poi.key.empty() ? "poi " + std::to_string(poi.poi_id) : poi.key) + "/" + anchor.mark);
            }
        }
        out.push_back(found);
        if (anchor.max_anchors != 0 && out.size() >= anchor.max_anchors) break;
    }
    return out;
}

// Dry land at (x, y) or close to it, or nothing.
std::optional<Position> land_at(const ITerrain* terrain, std::uint32_t map_id, float x, float y, float search) {
    if (!terrain || terrain->is_dry_land(map_id, x, y)) return Position{map_id, x, y, Facing::south};
    auto near = terrain->find_walkable_near(map_id, x, y, search);
    if (near && terrain->is_dry_land(map_id, near->x, near->y)) return near;
    return std::nullopt;
}

// The place closest to (x, y) that can be reached from the anchor walking over
// dry land: an NPC beyond a river or on an islet would be of no use. Places that
// are not `clear` are only used when there is no other.
std::optional<Position> reachable_from(const ITerrain& terrain, const Anchor& anchor, float x, float y,
                                       const std::function<bool(const Position&)>& clear) {
    constexpr int kReach = 16;  // tiles around the anchor
    constexpr int kSide = 2 * kReach + 1;
    if (!terrain.is_dry_land(anchor.map_id, anchor.x, anchor.y)) return std::nullopt;
    const float centre_x = std::floor(anchor.x) + 0.5f;
    const float centre_y = std::floor(anchor.y) + 0.5f;
    std::array<bool, kSide * kSide> seen{};
    std::vector<std::pair<int, int>> tiles{{0, 0}};  // offsets from the anchor's tile, in walking order
    seen[kReach * kSide + kReach] = true;
    Position nearest{anchor.map_id, centre_x, centre_y, Facing::south};
    std::optional<Position> best;  // the nearest of the clear ones
    auto closer = [&](const Position& a, const Position& b) {
        return centre_distance(a.x, a.y, x, y) < centre_distance(b.x, b.y, x, y);
    };
    for (std::size_t next = 0; next < tiles.size(); ++next) {
        const auto [tx, ty] = tiles[next];
        Position at{anchor.map_id, centre_x + static_cast<float>(tx), centre_y + static_cast<float>(ty), Facing::south};
        if (std::floor(at.x) == std::floor(x) && std::floor(at.y) == std::floor(y)) {
            at.x = x;  // exactly where it was designed
            at.y = y;
            if (clear(at)) return at;
        }
        if (closer(at, nearest)) nearest = at;
        if ((!best || closer(at, *best)) && clear(at)) best = at;
        for (const auto& [dx, dy] : {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) {
            const int nx = tx + dx, ny = ty + dy;
            if (std::abs(nx) > kReach || std::abs(ny) > kReach) continue;
            bool& known = seen[static_cast<std::size_t>((ny + kReach) * kSide + nx + kReach)];
            if (known) continue;
            known = true;
            if (terrain.is_dry_land(anchor.map_id, centre_x + static_cast<float>(nx), centre_y + static_cast<float>(ny))) {
                tiles.emplace_back(nx, ny);
            }
        }
    }
    return best.value_or(nearest);
}

}  // namespace

// R2-R4: the same seed and data give exactly the same points.
std::vector<SpawnPoint> CreaturesService::generate_spawn_points() const {
    std::vector<SpawnPoint> out;
    const ITerrain* terrain = world_.services().get<ITerrain>();
    const std::uint64_t world_seed = terrain ? terrain->seed(settings_.world_map) : 0;

    // R4: the level of each instance = template range x region range.
    auto level_range = [&](const CreatureTemplate& tmpl, const Position& at, std::int32_t offset) {
        std::pair<std::uint8_t, std::uint8_t> range{tmpl.info.min_level, tmpl.info.max_level};
        if (!terrain) return range;
        const auto region = terrain->region(at.map_id, terrain->at(at.map_id, at.x, at.y).region_id);
        if (!region) return range;
        const int low = std::max<int>(region->level + offset, tmpl.info.min_level);
        const int high = std::min<int>(region->level + 3 + offset, tmpl.info.max_level);
        if (low <= high) range = {static_cast<std::uint8_t>(low), static_cast<std::uint8_t>(high)};
        return range;
    };
    // R3: never next to a graveyard (the spirit healer's spot).
    auto clear_of_graveyards = [&](const Position& at) {
        if (!terrain) return true;
        const auto graveyard = terrain->nearest_poi(at.map_id, PoiKind::graveyard, at.x, at.y, Faction::none);
        return !graveyard || centre_distance(graveyard->x, graveyard->y, at.x, at.y) >= settings_.graveyard_clearance;
    };

    std::set<std::string> missing;

    // An NPC never stands on top of a new player nor of another NPC.
    const auto starts = terrain ? terrain->points_of_interest(settings_.world_map, PoiKind::start_location)
                                : std::vector<PointOfInterest>{};
    auto clear_for_npc = [&](const Position& at) {
        for (const auto& start : starts) {
            if (start.map_id == at.map_id && centre_distance(start.x, start.y, at.x, at.y) < settings_.npc_start_clearance) {
                return false;
            }
        }
        for (const auto& npc : out) {  // only fixed ones so far
            if (npc.position.map_id == at.map_id &&
                centre_distance(npc.position.x, npc.position.y, at.x, at.y) < settings_.npc_spacing) {
                return false;
            }
        }
        return true;
    };

    for (const auto& fixed : data_.fixed_spawns()) {
        const auto* tmpl = data_.find(fixed.entry);
        for (const auto& anchor : resolve_anchors(fixed.anchor, terrain, settings_.world_map, missing)) {
            std::optional<Position> at;
            if (terrain) at = reachable_from(*terrain, anchor, anchor.x + fixed.dx, anchor.y + fixed.dy, clear_for_npc);
            if (!at) at = land_at(terrain, anchor.map_id, anchor.x + fixed.dx, anchor.y + fixed.dy, 4.0f);
            if (!at) continue;
            if (!clear_for_npc(*at)) {
                log::warn("creature.npc_crowded", {{"entry", fixed.entry}, {"poi_id", anchor.key}});
            }
            SpawnPoint point;
            point.spawn_id = mix_hash(mix_hash(mix_hash(world_seed, anchor.map_id), 0xF1ED'0000ull + fixed.index), anchor.key);
            point.entry = fixed.entry;
            point.position = *at;
            point.level_min = tmpl->info.min_level;
            point.level_max = tmpl->info.max_level;
            point.respawn_secs = fixed.respawn_secs;
            point.movement = tmpl->movement_type;
            point.wander_radius = tmpl->wander_radius;
            if (!fixed.patrol.points.empty()) point.patrol = resolve_patrol(fixed, anchor.map_id, anchor.x, anchor.y, anchor.place);
            out.push_back(point);
        }
    }

    std::vector<std::pair<PointOfInterest, int>> sites;  // and the level of their region
    if (terrain) {
        for (const auto& site : terrain->points_of_interest(settings_.world_map, PoiKind::landmark)) {
            if (const auto region = terrain->region(site.map_id, site.region_id)) sites.emplace_back(site, region->level);
        }
    }

    std::uint32_t next_pack = 1;
    for (const auto& rule : data_.rules()) {
        std::uint32_t total_weight = 0;
        for (const auto& e : rule.entries) total_weight += e.weight;
        // Wild creatures stay out of places. The exceptions are the marks and the
        // place the rule is about, but the village where players start is never one.
        std::string own_place;
        if (terrain && !rule.anchor.place.empty()) {
            const auto place = terrain->place(rule.anchor.place);
            if (place && place->kind != PoiKind::start_location) own_place = place->key;
        }
        auto inside_other_place = [&](const Position& at) {
            if (!terrain || !rule.anchor.mark.empty()) return false;
            const auto place = terrain->place_at(at.map_id, at.x, at.y, settings_.place_clearance);
            return place && place->key != own_place;
        };
        const bool by_zone = rule.anchor.zone != 0;
        const auto villages = terrain && (rule.own_ground || rule.start_clearance > 0.0f) ? terrain->points_of_interest(settings_.world_map, PoiKind::start_location)
                                                         : std::vector<PointOfInterest>{};
        // Whoever goes for a quest to a site of a weak province does not find at its
        // door the creatures of the strong one next to it.
        auto next_to_weaker_site = [&](const Position& at) {
            const auto region = terrain->region(at.map_id, terrain->at(at.map_id, at.x, at.y).region_id);
            return region && std::any_of(sites.begin(), sites.end(), [&](const auto& site) {
                return site.second + settings_.weaker_site_levels <= region->level &&
                       centre_distance(site.first.x, site.first.y, at.x, at.y) < settings_.weaker_site_clearance;
            });
        };
        auto fits = [&](const Position& at, const Anchor& anchor) {
            if (by_zone && terrain && next_to_weaker_site(at)) return false;
            if (!clear_of_graveyards(at)) return false;
            if (inside_other_place(at)) return false;
            if (std::any_of(villages.begin(), villages.end(), [&](const PointOfInterest& village) {
                    const float distance = std::hypot(at.x - village.x, at.y - village.y);
                    return village.map_id == at.map_id &&
                           (distance < rule.start_clearance || (rule.own_ground && distance + 0.1f < std::hypot(at.x - anchor.x, at.y - anchor.y)));
                })) return false;
            return anchor.region_id == 0 || terrain->at(at.map_id, at.x, at.y).region_id == anchor.region_id;
        };
        for (const auto& anchor : resolve_anchors(rule.anchor, terrain, settings_.world_map, missing)) {
            const std::uint64_t base = mix_hash(mix_hash(mix_hash(world_seed, anchor.map_id), rule.rule_id), anchor.key);
            std::mt19937_64 rng(base);
            auto groups = std::uniform_int_distribution<std::uint32_t>(rule.count_min, rule.count_max)(rng);
            if (by_zone) {
                const float tiles = std::numbers::pi_v<float> * (rule.radius * rule.radius - rule.min_distance * rule.min_distance);
                groups = static_cast<std::uint32_t>(std::lround(tiles * rule.density / 10'000.0f));
            }
            for (std::uint32_t group = 0; group < groups; ++group) {
                // Centre of the group: a few tries to land on clear, dry ground.
                std::optional<Position> centre;
                // By zone, or on its own ground, there is only one: what falls in the sea
                // or in the ground next to it is lost, so the density is the same everywhere.
                const std::uint32_t attempts = rule.attempts != 0 ? rule.attempts : by_zone || rule.own_ground ? 1 : 6;
                for (std::uint32_t attempt = 0; attempt < attempts && !centre; ++attempt) {
                    const float angle = std::uniform_real_distribution<float>(0.0f, 2.0f * std::numbers::pi_v<float>)(rng);
                    float dist = std::uniform_real_distribution<float>(rule.min_distance, rule.radius)(rng);
                    if (by_zone) {  // even over the area, not crowded in the middle
                        const float t = (dist - rule.min_distance) / (rule.radius - rule.min_distance);
                        const float near2 = rule.min_distance * rule.min_distance;
                        dist = std::sqrt(near2 + t * (rule.radius * rule.radius - near2));
                    }
                    auto at = land_at(terrain, anchor.map_id, anchor.x + dist * std::cos(angle),
                                      anchor.y + dist * std::sin(angle), 3.0f);
                    if (at && fits(*at, anchor)) centre = at;
                }
                if (!centre) continue;
                std::uint32_t pick = std::uniform_int_distribution<std::uint32_t>(1, total_weight)(rng);
                std::uint32_t entry = rule.entries.front().entry;
                for (const auto& e : rule.entries) {
                    if (pick <= e.weight) {
                        entry = e.entry;
                        break;
                    }
                    pick -= e.weight;
                }
                const auto* tmpl = data_.find(entry);
                const auto members = std::uniform_int_distribution<std::uint32_t>(rule.pack_min, rule.pack_max)(rng);
                const std::uint32_t pack = members > 1 ? next_pack++ : 0;
                for (std::uint32_t member = 0; member < members; ++member) {
                    Position at = *centre;
                    if (member > 0) {
                        const float dx = std::uniform_real_distribution<float>(-rule.pack_spread, rule.pack_spread)(rng);
                        const float dy = std::uniform_real_distribution<float>(-rule.pack_spread, rule.pack_spread)(rng);
                        if (!terrain || terrain->is_dry_land(at.map_id, at.x + dx, at.y + dy)) {
                            at.x += dx;
                            at.y += dy;
                        }
                    }
                    SpawnPoint point;
                    point.spawn_id = mix_hash(mix_hash(base, group), member);
                    point.entry = entry;
                    point.position = at;
                    std::tie(point.level_min, point.level_max) = level_range(*tmpl, at, rule.level_offset);
                    point.respawn_secs = rule.respawn_secs;
                    point.movement = rule.movement_type.value_or(tmpl->movement_type);
                    point.wander_radius = rule.wander_radius.value_or(tmpl->wander_radius);
                    point.pack_id = pack;
                    out.push_back(point);
                }
            }
        }
    }
    return out;
}

// The points of its route on the map. One without a way to be known is left out.
std::shared_ptr<const PatrolRoute> CreaturesService::resolve_patrol(const FixedSpawn& fixed, std::uint32_t map_id, float x,
                                                                    float y, const std::string& place) const {
    const auto* terrain = world_.services().get<ITerrain>();
    PatrolRoute route;
    route.loop = fixed.patrol.loop;
    for (const auto& point : fixed.patrol.points) {
        if (point.mark.empty()) {
            route.stops.push_back({x + point.dx, y + point.dy, point.wait_ms});
            continue;
        }
        const auto& key = point.place.empty() ? place : point.place;
        const auto mark = terrain ? terrain->mark(key, point.mark, map_id) : std::nullopt;
        if (mark) route.stops.push_back({mark->x + point.dx, mark->y + point.dy, point.wait_ms});
        else log::warn("creature.patrol_mark_missing", {{"entry", fixed.entry}, {"place", key}, {"mark", point.mark}});
    }
    if (route.stops.empty()) return nullptr;
    return std::make_shared<const PatrolRoute>(std::move(route));
}

std::vector<Position> CreaturesService::spawn_positions(std::uint32_t entry) const {
    std::vector<Position> out;
    for (const auto& point : points_) {
        if (point.entry == entry) out.push_back(point.position);
    }
    return out;
}

std::vector<std::uint32_t> CreaturesService::entries() const {
    std::vector<std::uint32_t> out;
    for (const auto& [entry, tmpl] : data_.templates()) out.push_back(entry);
    return out;
}

void CreaturesService::add_spawn_point(SpawnPoint point) {
    if (point_index_.contains(point.spawn_id)) return;
    point_index_[point.spawn_id] = points_.size();
    points_.push_back(std::move(point));
    schedule(points_.back());
}

void CreaturesService::schedule(const SpawnPoint& point) { due_.emplace(point.respawn_at_ms, point.spawn_id); }

SpawnPoint* CreaturesService::point_of(std::uint64_t spawn_id) {
    auto it = point_index_.find(spawn_id);
    return it == point_index_.end() ? nullptr : &points_[it->second];
}

// R7: the saved timers are read first, so a restart does not give rares away.
void CreaturesService::start_populate() {
    populate_started_ = true;
    auto saved = std::make_shared<std::unordered_map<std::uint64_t, std::int64_t>>();
    world_.characters_db().post(
        [saved](db::Database& db) {
            auto stmt = db.prepare("SELECT spawn_id, respawn_at FROM creature_respawn");
            while (stmt.step()) (*saved)[static_cast<std::uint64_t>(stmt.column_int(0))] = stmt.column_int(1);
        },
        [this, saved] { finish_populate(*saved); });
}

void CreaturesService::finish_populate(const std::unordered_map<std::uint64_t, std::int64_t>& saved_respawns) {
    for (auto& point : generate_spawn_points()) add_spawn_point(point);
    const auto now_unix = db::unix_now();
    for (auto& point : points_) {
        auto it = saved_respawns.find(point.spawn_id);
        if (it != saved_respawns.end() && it->second > now_unix) {
            point.respawn_at_ms = world_.now_ms() + 1000ull * static_cast<std::uint64_t>(it->second - now_unix);
            point.persisted = true;
            schedule(point);
        }
    }
    populated_ = true;
    log::info("creatures.populated", {{"spawn_points", points_.size()}, {"saved_timers", saved_respawns.size()}});
    respawn_due_points();
}

std::uint32_t CreaturesService::respawn_secs_for(const SpawnPoint& point, const CreatureTemplate& tmpl) {
    if (point.respawn_secs > 0) return point.respawn_secs;
    if (tmpl.respawn_secs_override > 0) return tmpl.respawn_secs_override;
    const auto& rank = data_.rank(tmpl.info.rank);
    return std::uniform_int_distribution<std::uint32_t>(rank.respawn_min_secs, rank.respawn_max_secs)(rng_);
}

// R6, R8: points whose timer is due appear, unless a player stands on them.
void CreaturesService::respawn_due_points() {
    const auto now = world_.now_ms();
    auto* visibility = world_.services().get<IVisibility>();
    while (!due_.empty() && due_.top().first <= now) {
        const auto [at, spawn_id] = due_.top();
        due_.pop();
        SpawnPoint* found = point_of(spawn_id);
        if (!found || !found->alive.empty() || found->respawn_at_ms != at) continue;
        SpawnPoint& point = *found;
        const auto* tmpl = data_.find(point.entry);
        if (!tmpl) continue;
        if (point.respawn_at_ms != 0 && visibility && point.delays < settings_.respawn_max_delays &&
            !visibility->players_near(point.position, settings_.respawn_blocking_radius).empty()) {
            ++point.delays;
            point.respawn_at_ms = now + settings_.respawn_retry_ms;
            schedule(point);
            metrics().increment("creatures.respawn_delayed");
            continue;
        }
        const bool respawn = point.respawn_at_ms != 0;
        if (point.persisted) delete_respawn(point);
        spawn_instance(*tmpl, point.position, roll_level(point.level_min, point.level_max), &point);
        if (respawn) metrics().increment("creatures.respawned");
    }
}

void CreaturesService::save_respawn(SpawnPoint& point, std::uint8_t rank) {
    point.persisted = true;
    const auto now = world_.now_ms();
    const std::int64_t at = db::unix_now() + static_cast<std::int64_t>((point.respawn_at_ms > now ? point.respawn_at_ms - now : 0) / 1000);
    const auto map = point.position.map_id;
    const auto id = static_cast<std::int64_t>(point.spawn_id);
    world_.characters_db().post([map, id, at, rank](db::Database& db) {
        db.prepare("INSERT OR REPLACE INTO creature_respawn (map, spawn_id, respawn_at, rank) VALUES (?1, ?2, ?3, ?4)")
            .bind(1, map)
            .bind(2, id)
            .bind(3, at)
            .bind(4, static_cast<int>(rank))
            .run();
    });
}

void CreaturesService::delete_respawn(SpawnPoint& point) {
    point.persisted = false;
    const auto id = static_cast<std::int64_t>(point.spawn_id);
    world_.characters_db().post([id](db::Database& db) {
        db.prepare("DELETE FROM creature_respawn WHERE spawn_id = ?1").bind(1, id).run();
    });
}

// ------------------------------------------------------- death, corpses ---

// S7: the corpse stays for the loot (12), the respawn timer starts now (R6).
void CreaturesService::on_killed(const CreatureKilled& event) {
    Creature* creature = world_.find_creature(event.creature);
    auto* state = creature ? state_of(*creature) : nullptr;
    if (!state || state->state == AiState::dead) return;
    const auto now = world_.now_ms();
    state->state = AiState::dead;
    state->target = {};
    state->attacking = false;
    state->wander_to.reset();
    awake_.insert(creature->guid());  // until its corpse is gone
    fights_.won(creature->guid());
    const bool no_corpse = has_extra_flag(state->tmpl->info, CreatureFlagExtra::no_corpse);
    state->corpse_until_ms = now + (no_corpse ? 0 : settings_.corpse_ms);
    metrics().increment("creatures.killed");
    if (state->tmpl->info.rank == 3) {
        log::info("creature.boss_killed", {{"entry", creature->entry}, {"killer", event.killer.raw}});
    }
    if (state->spawn_id == 0) return;
    if (SpawnPoint* point = point_of(state->spawn_id)) {
        point->respawn_at_ms = now + 1000ull * respawn_secs_for(*point, *state->tmpl);
        if (state->tmpl->info.rank >= 2) save_respawn(*point, state->tmpl->info.rank);  // R7
    }
}

// ----------------------------------------------------------------- tick ---

void CreaturesService::update(std::chrono::milliseconds elapsed) {
    if (!populate_started_) start_populate();
    if (!populated_) return;
    const auto now = world_.now_ms();
    const float dt = static_cast<float>(elapsed.count()) / 1000.0f;

    // A copy: the AI and the corpses may remove creatures while we walk.
    const auto started = std::chrono::steady_clock::now();
    paths_.begin_tick();
    if (now >= next_wake_ms_) {
        next_wake_ms_ = now + settings_.sleep_check_ms;
        wake_near_players();
    }
    const std::vector<ObjectGuid> guids(awake_.begin(), awake_.end());
    for (const auto guid : guids) {
        Creature* creature = world_.find_creature(guid);
        if (!creature) {
            managed_.erase(guid);  // removed by someone else
            awake_.erase(guid);
            continue;
        }
        auto* state = state_of(*creature);
        if (state->state == AiState::dead) {
            if (now < state->corpse_until_ms) continue;
            const auto* loot = world_.services().get<ILoot>();
            if (!loot || !loot->holds_corpse(guid)) remove_creature(guid, true);  // 12, R10
            continue;
        }
        update_ai(*creature, *state, dt);
    }
    fights_.update(elapsed);
    respawn_due_points();
    if (now >= next_gossip_check_ms_) {
        next_gossip_check_ms_ = now + settings_.aggro_check_ms;
        close_far_gossips();
    }
    report_load(static_cast<std::uint64_t>(
        std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - started).count()));
}

// R25: from the players, and not from the thousands of creatures.
void CreaturesService::wake_near_players() {
    auto* visibility = world_.services().get<IVisibility>();
    if (!visibility) return;
    world_.for_each_player([&](Player& player) {
        for (const Entity* entity : visibility->entities_near(player.position, settings_.sleep_radius)) {
            if (entity->guid().type() != GuidType::creature) continue;
            wake(entity->guid());
            if (auto* state = state_of(static_cast<const Creature&>(*entity))) state->seen_ms = world_.now_ms();
        }
    });
}

// What the creatures cost: counters for the dashboards, and a line every minute.
void CreaturesService::report_load(std::uint64_t took_us) {
    metrics().increment("creatures.ticks");
    metrics().increment("creatures.awake_ticks", awake_.size());
    metrics().increment("creatures.tick_us", took_us);
    const auto now = world_.now_ms();
    ++load_.ticks;
    load_.awake += awake_.size();
    load_.total_us += took_us;
    load_.max_us = std::max(load_.max_us, took_us);
    if (now < load_.since_ms + settings_.load_log_ms) return;
    log::info("creatures.load", {{"total", managed_.size()}, {"awake", load_.awake / load_.ticks}, {"fights", fights_.size()},
                                 {"tick_us", load_.total_us / load_.ticks}, {"max_tick_us", load_.max_us}});
    load_ = {};
    load_.since_ms = now;
}

// R7: an orderly shutdown keeps every timer of more than 60 s.
void CreaturesService::shutdown() {
    const auto now = world_.now_ms();
    for (auto& point : points_) {
        if (!point.alive.empty() || point.respawn_at_ms <= now + 1000ull * settings_.persist_on_shutdown_secs) continue;
        const auto* tmpl = data_.find(point.entry);
        save_respawn(point, tmpl ? tmpl->info.rank : 0);
    }
}

}  // namespace tf::s08
