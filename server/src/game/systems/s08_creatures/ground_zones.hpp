// Announced areas on the floor (SMSG_GROUND_ZONE): the client draws the
// warning, and the server decides who is inside when it is over
// (docs/sistemas/08-criaturas-y-pnj.md, "Áreas avisadas").
//
// Boss scripts create them (boss_fights.cpp). A zone hurts only players that
// its caster may attack (05), and dies with the fight.
#pragma once

#include "common/opcodes.hpp"
#include "game/core/entity.hpp"
#include "game/systems/s08_creatures/boss_script.hpp"

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <map>
#include <optional>
#include <random>
#include <unordered_set>
#include <vector>

namespace tf {
class World;
struct Packet;
}  // namespace tf

namespace tf::s08 {

struct GroundArea {
    GroundShape shape = GroundShape::GROUND_CIRCLE;
    // Like SMSG_GROUND_ZONE. A line starts at (x, y) and goes `size_a` tiles
    // towards `angle`; a cone too, opening size_b radians in total.
    float x = 0.0f, y = 0.0f;
    float size_a = 0.0f, size_b = 0.0f, angle = 0.0f;
    std::vector<std::pair<std::int32_t, std::int32_t>> tiles;  // GROUND_TILES, sorted

    bool contains(float px, float py) const;
    float reach() const;  // nothing of it is further than this from (x, y)
};

struct GroundZone {
    ObjectGuid caster;
    std::uint32_t map_id = 0;
    float arena_x = 0.0f, arena_y = 0.0f, arena_radius = 25.0f;  // whom `safe` and an empty `areas` reach
    std::vector<GroundArea> areas;  // empty = everybody in the arena, and nothing is drawn
    float origin_x = 0.0f, origin_y = 0.0f;  // what pushes and knockbacks point away from
    GroundStyle style = GroundStyle::GROUND_DANGER;
    bool safe = false;              // hits those who are in none of the areas
    std::uint32_t warn_ms = 0, active_ms = 0, tick_ms = 1000;
    bool until_reset = false;
    script::Hit hit;
    float push_speed = 0.0f;        // tiles per second while it is active; 0 = no push
    script::Push::Way push_way = script::Push::Way::direction;
    float push_angle = 0.0f;
    std::uint32_t phase = 0;        // the phase that made it; 0 = outlives them
};

class GroundZones {
public:
    GroundZones(World& world, std::uint64_t seed) : world_(world), rng_(seed) {}

    void add(GroundZone zone);
    void remove_of(ObjectGuid caster);                          // the fight is over
    void remove_phase(ObjectGuid caster, std::uint32_t phase);  // only what that phase made
    void update(std::chrono::milliseconds elapsed);
    std::size_t size() const { return zones_.size(); }

private:
    // What goes in one message (at most 255 tiles each).
    struct Drawn {
        std::uint32_t wire_id = 0;
        std::size_t area = 0;
        std::size_t first_tile = 0, tile_count = 0;
    };
    struct Active {
        GroundZone zone;
        std::vector<Drawn> drawn;
        std::uint64_t warned_at = 0;  // the warning is over: it starts to hit
        std::uint64_t ends_at = 0;
        std::uint64_t next_hit = 0;
        std::uint64_t next_look = 0;  // for players that have come close
        std::unordered_set<ObjectGuid, ObjectGuidHash> viewers;
    };
    // Someone flying after a knockback.
    struct Flight {
        ObjectGuid player;
        float vx = 0.0f, vy = 0.0f;
        std::uint64_t until = 0;
    };

    void show(Active& active);
    Packet packet_for(const Active& active, const Drawn& drawn) const;
    void erase(std::uint32_t id, bool tell);
    std::vector<ObjectGuid> affected(const GroundZone& zone) const;
    void hit(std::uint32_t id);
    void push(const GroundZone& zone, float dt);
    void carry(Player& player, float dx, float dy);

    World& world_;
    std::mt19937_64 rng_;
    std::map<std::uint32_t, Active> zones_;  // by the id of their first message
    std::vector<Flight> flights_;
    std::uint32_t next_id_ = 1;
};

}  // namespace tf::s08
