#include "game/systems/s08_creatures/ground_zones.hpp"

#include "common/metrics.hpp"
#include "common/packet.hpp"
#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s06_spells.hpp"
#include "game/core/contracts/s07_death.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s21_movement.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/core/contracts/s25_dungeons.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace tf::s08 {

using script::Push;

namespace {

constexpr float kViewRadius = 45.0f;             // a bit more than what a client sees (21)
constexpr std::uint32_t kLookMs = 250;
constexpr std::size_t kTilesPerPacket = 255;     // the length of a list is a u8
constexpr std::uint32_t kUntilResetMs = 3'600'000;  // what the client is told: one hour
constexpr std::uint32_t kKnockbackMs = 300;

std::uint32_t left(std::uint64_t until, std::uint64_t now) {
    return until > now ? static_cast<std::uint32_t>(until - now) : 0;
}

}  // namespace

bool GroundArea::contains(float px, float py) const {
    const float dx = px - x, dy = py - y;
    const float d = std::hypot(dx, dy);
    switch (shape) {
        case GroundShape::GROUND_CIRCLE: return d <= size_a;
        case GroundShape::GROUND_RING: return d <= size_a && d >= size_b;
        case GroundShape::GROUND_LINE: {
            const float along = dx * std::cos(angle) + dy * std::sin(angle);
            const float across = -dx * std::sin(angle) + dy * std::cos(angle);
            return along >= 0.0f && along <= size_a && std::abs(across) <= size_b / 2.0f;
        }
        case GroundShape::GROUND_CONE: {
            if (d > size_a) return false;
            if (d < 0.01f) return true;
            const float turn = std::remainder(std::atan2(dy, dx) - angle, 2.0f * std::numbers::pi_v<float>);
            return std::abs(turn) <= size_b / 2.0f + 1e-4f;
        }
        case GroundShape::GROUND_TILES:
            return std::binary_search(tiles.begin(), tiles.end(),
                                      std::pair{static_cast<std::int32_t>(std::floor(px)), static_cast<std::int32_t>(std::floor(py))});
    }
    return false;
}

float GroundArea::reach() const {
    if (shape == GroundShape::GROUND_LINE) return std::hypot(size_a, size_b / 2.0f);
    if (shape != GroundShape::GROUND_TILES) return size_a;
    float far = 0.0f;
    for (const auto& [tx, ty] : tiles) {
        far = std::max(far, std::hypot(static_cast<float>(tx) + 0.5f - x, static_cast<float>(ty) + 0.5f - y) + 1.0f);
    }
    return far;
}

// ------------------------------------------------------- life of a zone ---

void GroundZones::add(GroundZone zone) {
    const auto now = world_.now_ms();
    Active active;
    active.warned_at = now + zone.warn_ms;
    active.ends_at = active.warned_at + (zone.until_reset ? kUntilResetMs : zone.active_ms);
    active.next_hit = active.warned_at;
    const std::uint32_t id = next_id_;
    for (std::size_t i = 0; i < zone.areas.size(); ++i) {
        auto& area = zone.areas[i];
        std::sort(area.tiles.begin(), area.tiles.end());
        std::size_t first = 0;
        do {  // once, unless it has too many tiles for one message
            const std::size_t count = std::min(area.tiles.size() - first, kTilesPerPacket);
            active.drawn.push_back({next_id_++, i, first, count});
            first += count;
        } while (first < area.tiles.size());
    }
    if (zone.areas.empty()) ++next_id_;
    active.zone = std::move(zone);
    metrics().increment("boss.zones");
    show(zones_.emplace(id, std::move(active)).first->second);
}

void GroundZones::erase(std::uint32_t id, bool tell) {
    auto it = zones_.find(id);
    if (it == zones_.end()) return;
    if (tell) {
        for (const auto viewer : it->second.viewers) {
            const Player* player = world_.find_player(viewer);
            if (!player || player->position.map_id != it->second.zone.map_id) continue;
            for (const auto& drawn : it->second.drawn) {
                Packet packet{Opcode::SMSG_GROUND_ZONE_REMOVED, {}};
                packet.payload.write_u32(drawn.wire_id);
                world_.send_to(*player, std::move(packet));
            }
        }
    }
    zones_.erase(it);
}

void GroundZones::remove_of(ObjectGuid caster) {
    for (auto it = zones_.begin(); it != zones_.end();) {
        const auto current = it++;
        if (current->second.zone.caster == caster) erase(current->first, true);
    }
}

void GroundZones::remove_phase(ObjectGuid caster, std::uint32_t phase) {
    for (auto it = zones_.begin(); it != zones_.end();) {
        const auto current = it++;
        if (current->second.zone.caster == caster && current->second.zone.phase == phase) erase(current->first, true);
    }
}

void GroundZones::update(std::chrono::milliseconds elapsed) {
    const auto now = world_.now_ms();
    const float dt = static_cast<float>(elapsed.count()) / 1000.0f;
    // The ids first: a hit can end the fight, and with it any zone.
    std::vector<std::uint32_t> ids;
    ids.reserve(zones_.size());
    for (const auto& [id, active] : zones_) ids.push_back(id);
    for (const auto id : ids) {
        auto it = zones_.find(id);
        if (it == zones_.end()) continue;
        Active& active = it->second;
        if (now >= active.next_look) show(active);
        if (now < active.warned_at) continue;
        if (active.zone.push_speed > 0 && now > active.warned_at && now <= active.ends_at) push(active.zone, dt);
        // The first hit is at the end of the warning; the last one, before the end.
        if (now >= active.next_hit && (active.next_hit < active.ends_at || active.next_hit == active.warned_at)) {
            active.next_hit += active.zone.tick_ms;
            hit(id);
            it = zones_.find(id);
            if (it == zones_.end()) continue;
        }
        if (now >= it->second.ends_at) erase(id, false);  // the client counts the time too
    }

    for (const auto& flight : flights_) {
        if (Player* player = world_.find_player(flight.player)) carry(*player, flight.vx * dt, flight.vy * dt);
    }
    std::erase_if(flights_, [&](const Flight& f) { return now + elapsed.count() >= f.until; });
}

// ------------------------------------------------------------- drawing ---

// Whoever comes close later also gets it, with the time that is left.
void GroundZones::show(Active& active) {
    active.next_look = world_.now_ms() + kLookMs;
    auto* visibility = world_.services().get<IVisibility>();
    if (!visibility || active.drawn.empty()) return;
    const GroundZone& zone = active.zone;
    // Gone, or on another map: its client has forgotten the zone.
    std::erase_if(active.viewers, [&](ObjectGuid guid) {
        const Player* player = world_.find_player(guid);
        return !player || player->position.map_id != zone.map_id;
    });
    for (const auto& area : zone.areas) {
        for (Player* player : visibility->players_near({zone.map_id, area.x, area.y, Facing::south}, kViewRadius + area.reach())) {
            if (!active.viewers.insert(player->guid()).second) continue;
            for (const auto& drawn : active.drawn) world_.send_to(*player, packet_for(active, drawn));
        }
    }
}

Packet GroundZones::packet_for(const Active& active, const Drawn& drawn) const {
    const auto now = world_.now_ms();
    const GroundArea& area = active.zone.areas[drawn.area];
    Packet packet{Opcode::SMSG_GROUND_ZONE, {}};
    auto& b = packet.payload;
    b.write_u32(drawn.wire_id);
    b.write_u64(active.zone.caster.raw);
    b.write_u32(active.zone.hit.spell_id);
    b.write_u8(static_cast<std::uint8_t>(area.shape));
    b.write_u8(static_cast<std::uint8_t>(active.zone.style));
    b.write_f32(area.x);
    b.write_f32(area.y);
    b.write_f32(area.size_a);
    b.write_f32(area.size_b);
    b.write_f32(area.angle);
    b.write_u32(left(active.warned_at, now));
    b.write_u32(left(active.ends_at, std::max(now, active.warned_at)));
    b.write_u8(static_cast<std::uint8_t>(drawn.tile_count));
    for (std::size_t i = 0; i < drawn.tile_count; ++i) {
        const auto& [x, y] = area.tiles[drawn.first_tile + i];
        b.write_i32(x);
        b.write_i32(y);
    }
    return packet;
}

// -------------------------------------------------------------- effects ---

std::vector<ObjectGuid> GroundZones::affected(const GroundZone& zone) const {
    std::vector<ObjectGuid> out;
    auto* visibility = world_.services().get<IVisibility>();
    const auto* combat = world_.services().get<ICombat>();
    const auto* stats = world_.services().get<IUnitStats>();
    const auto* death = world_.services().get<IDeath>();
    const Entity* caster = world_.find_entity(zone.caster);
    if (!visibility || !caster) return out;
    auto consider = [&](Player* player) {
        if (std::find(out.begin(), out.end(), player->guid()) != out.end()) return;
        const bool inside = std::any_of(zone.areas.begin(), zone.areas.end(), [&](const GroundArea& area) {
            return area.contains(player->position.x, player->position.y);
        });
        if (!zone.areas.empty() && inside == zone.safe) return;
        if ((stats && !stats->is_alive(*player)) || (death && death->is_ghost(*player))) return;
        if (combat && !combat->can_attack(*caster, *player)) return;
        out.push_back(player->guid());
    };
    if (zone.safe || zone.areas.empty()) {
        for (Player* p : visibility->players_near({zone.map_id, zone.arena_x, zone.arena_y, Facing::south}, zone.arena_radius)) consider(p);
        return out;
    }
    for (const auto& area : zone.areas) {
        for (Player* p : visibility->players_near({zone.map_id, area.x, area.y, Facing::south}, area.reach())) consider(p);
    }
    return out;
}

void GroundZones::hit(std::uint32_t id) {
    const Active& active = zones_.at(id);
    if (!active.zone.hit.harms()) return;
    const script::Hit what = active.zone.hit;
    const ObjectGuid caster_guid = active.zone.caster;
    const float from_x = active.zone.origin_x, from_y = active.zone.origin_y;
    const auto victims = affected(active.zone);
    metrics().increment("boss.zone_hits", victims.size());

    auto* combat = world_.services().get<ICombat>();
    auto* spells = world_.services().get<ISpells>();
    const auto* stats = world_.services().get<IUnitStats>();
    const auto* creatures = world_.services().get<ICreatures>();
    for (const auto guid : victims) {
        // Looked up every time: a reflected hit may have ended everything.
        Entity* caster = world_.find_entity(caster_guid);
        Player* player = world_.find_player(guid);
        if (!caster || !player || !zones_.contains(id)) return;
        float amount = static_cast<float>(std::uniform_int_distribution<std::uint32_t>(what.damage_min, what.damage_max)(rng_));
        if (stats && what.damage_pct > 0) {
            float part = static_cast<float>(stats->max_health(*player)) * what.damage_pct / 100.0f;
            // 05 puts damage_multiplier() on the whole hit; this part has its own (25, R14).
            if (const auto* dungeons = world_.services().get<IDungeons>()) {
                part *= dungeons->mechanic_multiplier(*caster) / dungeons->damage_multiplier(*caster);
            }
            amount += part;
        }
        // 05 scales the damage of spells by itself (spell_damage_multiplier).
        if (what.spell_id == 0 && creatures && caster->guid().type() == GuidType::creature) {
            amount *= creatures->spell_damage_multiplier(static_cast<const Creature&>(*caster));
        }
        if (combat && amount >= 1.0f) {
            combat->deal_damage(*caster, *player, static_cast<std::uint32_t>(std::lround(amount)), what.school, what.spell_id);
        }
        if (stats && !stats->is_alive(*player)) continue;
        if (spells && what.aura != 0) spells->apply_aura(*player, what.aura, caster_guid);
        if (what.knockback > 0) {
            float dx = player->position.x - from_x, dy = player->position.y - from_y;
            const float d = std::hypot(dx, dy);
            if (d < 0.01f) {
                dx = 1.0f;
                dy = 0.0f;
            } else {
                dx /= d;
                dy /= d;
            }
            const float speed = what.knockback * 1000.0f / static_cast<float>(kKnockbackMs);
            flights_.push_back({guid, dx * speed, dy * speed, world_.now_ms() + kKnockbackMs});
        }
    }
}

void GroundZones::push(const GroundZone& zone, float dt) {
    const float step = zone.push_speed * dt;
    const float from_x = zone.origin_x, from_y = zone.origin_y;
    for (const auto guid : affected(zone)) {
        Player* player = world_.find_player(guid);
        if (!player) continue;
        float dx = std::cos(zone.push_angle), dy = std::sin(zone.push_angle);
        float length = step;
        if (zone.push_way != Push::Way::direction) {
            dx = player->position.x - from_x;
            dy = player->position.y - from_y;
            const float d = std::hypot(dx, dy);
            if (d < 0.05f) continue;
            dx /= d;
            dy /= d;
            if (zone.push_way == Push::Way::toward) {
                dx = -dx;
                dy = -dy;
                length = std::min(step, d);
            }
        }
        carry(*player, dx * length, dy * length);
    }
}

// The player keeps its own movement: it can walk against the push (21).
void GroundZones::carry(Player& player, float dx, float dy) {
    if (auto* movement = world_.services().get<IMovement>()) {
        movement->carry(player, dx, dy);
        return;
    }
    const auto* terrain = world_.services().get<ITerrain>();
    Position to = player.position;
    if (!terrain || terrain->is_walkable(to.map_id, to.x + dx, to.y)) to.x += dx;
    if (!terrain || terrain->is_walkable(to.map_id, to.x, to.y + dy)) to.y += dy;
    if (auto* visibility = world_.services().get<IVisibility>()) visibility->relocate(player, to);
}

}  // namespace tf::s08
