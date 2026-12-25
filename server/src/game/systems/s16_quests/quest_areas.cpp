// Where each objective of a quest can be done, for the map (SMSG_QUEST_AREAS):
// the server knows it from the spawn points, the loot tables and the places,
// so nobody has to draw it by hand for each quest.
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s12_loot.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/systems/s16_quests/quests.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <cmath>
#include <limits>

namespace tf::s16 {

namespace {

constexpr std::uint8_t kTurnIn = 255;       // "objective" of the NPC that ends the quest
constexpr std::size_t kMaxAreas = 6;        // per objective: the closest ones, a map full of circles says nothing
constexpr float kClusterRadius = 45.0f;     // tiles: spawns this close make one area
constexpr float kAreaBorder = 6.0f;         // they wander a little
constexpr float kExploreRadius = 60.0f;     // a region is bigger, but its centre is a good place to go

struct Area {
    std::uint8_t objective = 0;
    Position centre;
    float radius = 0.0f;  // 0 = a point
};

float distance(const Position& a, const Position& b) {
    return a.map_id == b.map_id ? std::hypot(a.x - b.x, a.y - b.y) : std::numeric_limits<float>::max();
}

// Groups the points into circles, the closest to `from` first.
std::vector<Area> cluster(std::vector<Position> points, const Position& from, std::uint8_t objective) {
    std::sort(points.begin(), points.end(),
              [&](const Position& a, const Position& b) { return distance(a, from) < distance(b, from); });
    std::vector<Area> out;
    while (!points.empty() && out.size() < kMaxAreas) {
        const Position seed = points.front();
        const auto rest = std::stable_partition(points.begin(), points.end(),
                                                [&](const Position& p) { return distance(p, seed) <= kClusterRadius; });
        Area area{objective, seed, 0.0f};
        const auto count = static_cast<float>(rest - points.begin());
        area.centre.x = area.centre.y = 0.0f;
        for (auto it = points.begin(); it != rest; ++it) {
            area.centre.x += it->x / count;
            area.centre.y += it->y / count;
        }
        for (auto it = points.begin(); it != rest; ++it) area.radius = std::max(area.radius, distance(*it, area.centre));
        area.radius += kAreaBorder;
        points.erase(points.begin(), rest);
        out.push_back(area);
    }
    return out;
}

}  // namespace

// The quests that give an item another one asks for: the two ways out of the
// dilemma of a prologue. None if it has already taken one of them.
std::vector<const QuestTemplate*> QuestService::ways_to_get(Player& player, std::uint32_t item) {
    std::vector<const QuestTemplate*> ways;
    const auto& done = progress(player).rewarded;
    for (const auto* quest : catalog().all()) {
        if (!quest->enabled || (!quest->allowed_races.empty() && std::find(quest->allowed_races.begin(), quest->allowed_races.end(), player.race_id) == quest->allowed_races.end())) continue;
        if (std::none_of(quest->fixed_rewards.begin(), quest->fixed_rewards.end(), [&](const ItemReward& r) { return r.item == item; })) continue;
        if (done.contains(quest->id)) return {};
        ways.push_back(quest);
    }
    return ways;
}

void QuestService::send_areas(Player& player, const QuestTemplate& quest) {
    const auto* creatures = world_.services().get<ICreatures>();
    const auto* terrain = world_.services().get<ITerrain>();
    const auto* loot = world_.services().get<ILoot>();
    std::vector<Area> areas;
    // The closest one: the same innkeeper stands in every town.
    auto add_npc = [&](std::uint32_t entry, std::uint8_t objective) {
        const auto points = creatures ? creatures->spawn_positions(entry) : std::vector<Position>{};
        const auto nearest = std::min_element(points.begin(), points.end(), [&](const Position& a, const Position& b) {
            return distance(a, player.position) < distance(b, player.position);
        });
        if (nearest != points.end()) areas.push_back({objective, *nearest, 0.0f});
    };
    for (std::size_t i = 0; i < quest.objectives.size(); ++i) {
        const auto& o = quest.objectives[i];
        const auto index = static_cast<std::uint8_t>(i);
        std::vector<Position> points;
        switch (o.type) {
            case ObjectiveType::kill:
                if (creatures) points = creatures->spawn_positions(o.target);
                break;
            case ObjectiveType::collect:
                if (const auto ways = ways_to_get(player, o.target); !ways.empty()) {
                    for (const auto* way : ways) add_npc(way->starter_npc, index);
                    break;
                }
                if (!creatures || !loot) break;
                for (const auto entry : creatures->entries()) {
                    const auto* info = creatures->info(entry);
                    if (!info || info->loot_id == 0 || !loot->can_drop(info->loot_id, o.target)) continue;
                    const auto some = creatures->spawn_positions(entry);
                    points.insert(points.end(), some.begin(), some.end());
                }
                break;
            case ObjectiveType::talk: add_npc(o.target, index); break;
            case ObjectiveType::explore:
                if (!terrain) break;
                if (const auto place = o.place.empty() ? std::nullopt : terrain->place(o.place)) {
                    areas.push_back({index, Position{place->map_id, place->x, place->y, Facing::south}, 0.0f});
                } else if (const auto region = terrain->region(0, o.target)) {
                    areas.push_back({index, Position{region->map_id, region->center_x, region->center_y, Facing::south}, kExploreRadius});
                }
                break;
        }
        const auto circles = cluster(std::move(points), player.position, index);
        areas.insert(areas.end(), circles.begin(), circles.end());
    }
    add_npc(quest.ender_npc, kTurnIn);

    ByteBuffer b;
    b.write_u32(quest.id);
    b.write_u8(static_cast<std::uint8_t>(areas.size()));  // at most 4 x 6 + 1
    for (const auto& area : areas) {
        b.write_u8(area.objective);
        b.write_u32(area.centre.map_id);
        b.write_f32(area.centre.x);
        b.write_f32(area.centre.y);
        b.write_f32(area.radius);
    }
    world_.send_to(player, {Opcode::SMSG_QUEST_AREAS, std::move(b)});
}

}  // namespace tf::s16
