// Spawns anchored to places, marks and zones (docs/sistemas/08, "Anclas";
// S1 and S2 of odd/tasks/juego-completo.md).
#include "common/metrics.hpp"
#include "game/systems/s08_creatures/tests/creatures_fakes.hpp"
#include "game/systems/s22_worldgen/tests/worldgen_test_helpers.hpp"
#include "tests/tf_test.hpp"

#include <cmath>
#include <fstream>
#include <iostream>
#include <map>
#include <set>

using namespace tf;
using namespace tf::s08;
using tf::test::TestWorld;

namespace {

nlohmann::json read_data(const std::string& name) {
    std::ifstream in(std::filesystem::path(TF_DATA_DIR) / "s08_creatures" / name);
    return nlohmann::json::parse(in);
}

// The real templates with other spawns.
std::optional<CreatureData> data_with(const nlohmann::json& spawns, std::vector<std::string>& errors) {
    CreatureData data;
    const ContentFiles files{read_data("creature_templates.json"), read_data("creature_ranks.json"), read_data("creature_damage.json"),
                             read_data("gossip_menus.json"), spawns, read_data("../s06_spells/trainers.json")};
    if (!data.load(files, errors)) return std::nullopt;
    return data;
}

std::vector<SpawnPoint> points_of(World& world, const nlohmann::json& spawns) {
    std::vector<std::string> errors;
    auto data = data_with(spawns, errors);
    TF_CHECK(data.has_value());
    if (!data) return {};
    return CreaturesService(world, std::move(*data), Settings{}).generate_spawn_points();
}

std::uint64_t missing() { return metrics().counter("creature_anchor_missing_total"); }

}  // namespace

TF_TEST(creatures_anchor_by_place_and_mark) {
    TestWorld tw({"s22_worldgen"});
    const auto& terrain = *tw.world().services().get<ITerrain>();
    const auto points = points_of(tw.world(), {{"fixed", {{{"entry", 105}, {"anchor", {{"place", "city_human"}, {"mark", "bank"}}}},
                                                          {{"entry", 102}, {"anchor", {{"place", "poi_20_mirador_nao"}}}, {"dx", 1}, {"dy", 0}}}}});
    TF_CHECK_EQ(points.size(), 2u);
    if (points.size() != 2) return;
    const auto bank = *terrain.mark("city_human", "bank");
    TF_CHECK(points[0].position.x == bank.x && points[0].position.y == bank.y);
    const auto site = *terrain.place("poi_20_mirador_nao");
    TF_CHECK(std::hypot(points[1].position.x - site.x, points[1].position.y - site.y) < 3.0f);
}

TF_TEST(creatures_anchor_that_does_not_exist_is_an_error) {
    TestWorld tw({"s22_worldgen"});
    const auto before = missing();
    const auto points = points_of(tw.world(), {{"fixed", {{{"entry", 105}, {"anchor", {{"place", "city_atlantis"}, {"mark", "bank"}}}},
                                                          {{"entry", 105}, {"anchor", {{"place", "city_human"}, {"mark", "casino"}}}}}},
                                               {"rules", {{{"rule_id", 1}, {"entries", {{{"entry", 1}}}}, {"anchor", {{"zone", 77}}}, {"density", 1}}}}});
    TF_CHECK(points.empty());
    TF_CHECK_EQ(missing() - before, 3u);

    // What can be known without a world stops the server.
    std::vector<std::string> errors;
    TF_CHECK(!data_with({{"rules", {{{"rule_id", 1}, {"entries", {{{"entry", 1}}}}, {"anchor", {{"zone", 20}}}}}}}, errors));  // no density
    TF_CHECK(!data_with({{"fixed", {{{"entry", 105}, {"anchor", {{"zone", 20}}}}}}}, errors));
}

// However far the rule reaches, the creatures around one starting village do not
// go into the ground of another.
TF_TEST(creatures_rule_with_own_ground_stays_where_its_start_is_the_closest) {
    TestWorld tw({"s22_worldgen"});
    const auto& terrain = *tw.world().services().get<ITerrain>();
    const auto own = *terrain.place("start_elf");
    float reach = 1e9f;  // up to the next village
    for (const auto& start : terrain.points_of_interest(0, PoiKind::start_location)) {
        if (start.key != "start_elf") reach = std::min(reach, std::hypot(start.x - own.x, start.y - own.y));
    }
    auto intruders = [&](bool own_ground) {
        nlohmann::json rule = {{"rule_id", 1}, {"entries", {{{"entry", 1}}}}, {"anchor", {{"place", "start_elf"}}},
                               {"min_distance", 60}, {"radius", reach}, {"count_min", 90}, {"count_max", 90}};
        if (own_ground) rule["own_ground"] = true;
        const auto points = points_of(tw.world(), {{"rules", {rule}}});
        TF_CHECK(points.size() > 5u);
        return std::count_if(points.begin(), points.end(), [&](const SpawnPoint& point) {
            const float distance = std::hypot(point.position.x - own.x, point.position.y - own.y);
            const auto starts = terrain.points_of_interest(0, PoiKind::start_location);
            return std::any_of(starts.begin(), starts.end(), [&](const PointOfInterest& start) {
                return std::hypot(point.position.x - start.x, point.position.y - start.y) + 0.2f < distance;
            });
        });
    };
    TF_CHECK(intruders(false) > 0);
    TF_CHECK_EQ(intruders(true), 0);
}

// One alone on a coast may fall in the sea: with `attempts` it looks for ground again.
TF_TEST(creatures_rule_with_attempts_does_not_lose_a_lonely_creature) {
    TestWorld tw({"s22_worldgen"});
    const auto port = tw.world().services().get<ITerrain>()->points_of_interest(0, PoiKind::port).front().key;
    auto placed = [&](int attempts) {
        nlohmann::json rules = nlohmann::json::array();
        for (int id = 1; id <= 20; ++id) {
            rules.push_back({{"rule_id", id}, {"entries", {{{"entry", 1}}}}, {"anchor", {{"place", port}}},
                             {"min_distance", 115}, {"radius", 175}, {"own_ground", true}});
            if (attempts > 0) rules.back()["attempts"] = attempts;
        }
        return points_of(tw.world(), {{"rules", rules}}).size();
    };
    TF_CHECK(placed(0) < 20u);
    TF_CHECK_EQ(placed(60), 20u);
}

// Zone 31 (38-46) borders zone 25 (25-33): whoever goes for a quest to a site of
// the weak one does not find the creatures of the strong one at its door.
TF_TEST(creatures_of_a_strong_province_keep_away_from_the_sites_of_a_weak_one) {
    TestWorld tw({"s22_worldgen", "s17_zones"});
    const auto& terrain = *tw.world().services().get<ITerrain>();
    const nlohmann::json rule = {{"rule_id", 1}, {"entries", {{{"entry", 1}}}}, {"anchor", {{"zone", 31}}}, {"density", 40}};
    const auto points = points_of(tw.world(), {{"rules", {rule}}});
    TF_CHECK(points.size() > 50u);
    const auto weak = *terrain.place("poi_25_carro_mapas");
    const auto own = *terrain.place("poi_31_embarcadero");
    std::size_t next_to_the_weak = 0, next_to_its_own = 0;
    for (const auto& point : points) {
        next_to_the_weak += std::hypot(point.position.x - weak.x, point.position.y - weak.y) < 45.0f;
        next_to_its_own += std::hypot(point.position.x - own.x, point.position.y - own.y) < 45.0f;
    }
    TF_CHECK_EQ(next_to_the_weak, 0u);
    TF_CHECK(next_to_its_own > 0);
}

// The province of a starting village can have creatures too strong for who begins.
TF_TEST(creatures_rule_with_start_clearance_leaves_the_starting_villages_alone) {
    TestWorld tw({"s22_worldgen", "s17_zones"});
    const auto& terrain = *tw.world().services().get<ITerrain>();
    auto closest_to_a_start = [&](float clearance) {
        const nlohmann::json rule = {{"rule_id", 1}, {"entries", {{{"entry", 1}}}}, {"anchor", {{"zone", 8}}}, {"density", 16}, {"start_clearance", clearance}};
        const auto points = points_of(tw.world(), {{"rules", {rule}}});
        TF_CHECK(points.size() > 20u);
        float closest = 1e9f;
        for (const auto& point : points) {
            for (const auto& start : terrain.points_of_interest(0, PoiKind::start_location)) {
                closest = std::min(closest, std::hypot(point.position.x - start.x, point.position.y - start.y));
            }
        }
        return closest;
    };
    TF_CHECK(closest_to_a_start(0) < 100.0f);
    TF_CHECK(closest_to_a_start(175) >= 175.0f);
}

TF_TEST(creatures_anchor_by_zone_spreads_over_its_regions_outside_places) {
    TestWorld tw({"s22_worldgen"});
    const auto& terrain = *tw.world().services().get<ITerrain>();
    auto rule = [](std::uint32_t id, double density) {
        return nlohmann::json{{"rule_id", id}, {"entries", {{{"entry", 1}}}}, {"anchor", {{"zone", 20}}}, {"density", density}};
    };
    const auto points = points_of(tw.world(), {{"rules", {rule(1, 6.0)}}});
    std::map<std::uint32_t, int> per_region;
    for (const auto& point : points) {
        const auto region = terrain.at(0, point.position.x, point.position.y).region_id;
        ++per_region[region];
        TF_CHECK_EQ(terrain.region(0, region)->zone_id, 20u);
        TF_CHECK(terrain.is_dry_land(0, point.position.x, point.position.y));
        TF_CHECK(!terrain.place_at(0, point.position.x, point.position.y, 5.0f));
    }
    std::vector<std::uint32_t> provinces;
    for (const auto& region : terrain.regions(0)) {
        if (region.land && region.zone_id == 20) provinces.push_back(region.region_id);
    }
    TF_CHECK(per_region.size() * 10 > provinces.size() * 9);  // the whole zone, not only its first region
    TF_CHECK(points.size() > 80);
    // The density is what the number says: three times fewer, three times fewer.
    const auto few = points_of(tw.world(), {{"rules", {rule(1, 2.0)}}});
    TF_CHECK(few.size() * 2 < points.size() && few.size() * 5 > points.size());
    // Only some regions of the zone.
    auto one = rule(1, 6.0);
    const auto only = provinces[provinces.size() / 2];
    one["anchor"]["regions"] = {only};
    for (const auto& point : points_of(tw.world(), {{"rules", {one}}})) {
        TF_CHECK_EQ(terrain.at(0, point.position.x, point.position.y).region_id, only);
    }
}

// The real content on the real world: every anchor exists, and each service
// stands exactly at its mark.
TF_TEST(creatures_services_of_every_city_town_hamlet_and_camp_are_at_their_marks) {
    TestWorld tw({"s08_creatures", "s22_worldgen"});
    TF_CHECK(tw.installed_ok());
    const auto& terrain = tf::worldgen::test::terrain_of(tw);
    const auto& creatures = *static_cast<CreaturesService*>(tw.world().services().get<ICreatures>());
    const auto before = missing();
    const auto points = creatures.generate_spawn_points();
    TF_CHECK_EQ(missing() - before, 0u);
    auto expect = [&](const std::string& key, const std::string& name, NpcFlag flag) {
        const auto at = terrain.mark(key, name);
        TF_CHECK(at.has_value());
        const bool there = at && std::any_of(points.begin(), points.end(), [&](const SpawnPoint& p) {
            return p.position.x == at->x && p.position.y == at->y &&
                   (creatures.info(p.entry)->npc_flags & static_cast<std::uint32_t>(flag)) != 0;
        });
        if (!there) std::cout << "    nobody at " << key << "/" << name << "\n";
        TF_CHECK(there);
    };
    for (const auto& city : terrain.points_of_interest(0, PoiKind::capital)) {
        expect(city.key, "inn", NpcFlag::innkeeper);
        expect(city.key, "bank", NpcFlag::banker);
        expect(city.key, "flight", NpcFlag::flight_master);
        expect(city.key, "vendor_1", NpcFlag::vendor);
        expect(city.key, "class_1", NpcFlag::trainer);
        for (int i = 1; i <= 4; ++i) expect(city.key, "prof_" + std::to_string(i), NpcFlag::profession_trainer);
        for (int i = 1; i <= 6; ++i) expect(city.key, "guard_" + std::to_string(i), NpcFlag::guard);
    }
    for (const auto& town : terrain.points_of_interest(0, PoiKind::town)) {
        expect(town.key, "inn", NpcFlag::innkeeper);
        expect(town.key, "flight", NpcFlag::flight_master);
    }
    for (const auto kind : {PoiKind::town, PoiKind::hamlet, PoiKind::camp}) {
        for (const auto& place : terrain.points_of_interest(0, kind)) {
            expect(place.key, "vendor_1", NpcFlag::vendor);
            expect(place.key, "guard_1", NpcFlag::guard);
            expect(place.key, "guard_2", NpcFlag::guard);
        }
    }
    // No wolf walks about a square. Only the sites of the wild have creatures
    // inside: the camp of the bandits is the camp of the bandits. Rats and
    // crows live in the streets of the capitals.
    for (const auto& point : points) {
        if (creatures.info(point.entry)->npc_flags != 0) continue;
        const auto place = terrain.place_at(0, point.position.x, point.position.y, 2.0f);
        const bool critter = creatures.info(point.entry)->creature_type == static_cast<std::uint8_t>(CreatureKind::critter);
        const bool allowed = !place || place->kind == PoiKind::landmark || (critter && place->kind == PoiKind::capital);
        if (!allowed) std::cout << "    creature " << point.entry << " inside " << place->key << "\n";
        TF_CHECK(allowed);
    }
}
