// Announced areas: the message, who is hit and when, and everything the boss
// scripts can do with them (push, sweep, safe places, drawings of tiles).
#include "game/systems/s08_creatures/tests/boss_fixture.hpp"
#include "tests/tf_test.hpp"

#include <numbers>

using namespace tf;
using namespace tf::s08;
using namespace tf::s08::test;
using namespace std::chrono_literals;
using nlohmann::json;

namespace {

constexpr float kPi = std::numbers::pi_v<float>;

// The boss is at (50.5, 50.5) and does not move.
json still(const std::string& actions) {
    return {{"phases", {{{"id", "uno"}, {"movement", "stay"}, {"on_enter", json::parse("[" + actions + "]")}}}}};
}

GroundArea area(GroundShape shape, float a, float b, float angle) { return {shape, 10, 10, a, b, angle, {}}; }

}  // namespace

TF_TEST(ground_shapes_contain_what_is_drawn) {
    const auto circle = area(GroundShape::GROUND_CIRCLE, 3, 0, 0);
    TF_CHECK(circle.contains(12.9f, 10) && !circle.contains(13.1f, 10));
    const auto ring = area(GroundShape::GROUND_RING, 5, 3, 0);
    TF_CHECK(ring.contains(14, 10) && !ring.contains(12, 10) && !ring.contains(15.1f, 10));
    const auto line = area(GroundShape::GROUND_LINE, 8, 2, kPi / 2);  // southwards
    TF_CHECK(line.contains(10.9f, 17) && !line.contains(11.1f, 17) && !line.contains(10, 9.5f) && !line.contains(10, 18.1f));
    const auto cone = area(GroundShape::GROUND_CONE, 6, kPi / 2, kPi);  // westwards, 90 degrees
    TF_CHECK(cone.contains(5, 10) && cone.contains(7, 12.9f) && !cone.contains(8, 13) && !cone.contains(12, 10) && !cone.contains(3, 10));
    GroundArea tiles = area(GroundShape::GROUND_TILES, 0, 0, 0);
    tiles.tiles = {{4, 5}, {9, 9}};
    TF_CHECK(tiles.contains(4.9f, 5.1f) && !tiles.contains(5, 5) && tiles.contains(9.5f, 9.5f));
}

// The position that counts is the one at the end of the warning.
TF_TEST(ground_zone_hits_whoever_is_inside_when_the_warning_ends) {
    BossFixture f("zone_warning", still(R"({"action": "zone", "shape": "circle", "radius": 3, "warn_ms": 1000, "damage": [40, 40],
        "damage_pct": 10, "school": "SHADOW", "spell_id": 7001, "aura": 7002})"));
    Player& leaves = f.add(52, 50);
    Player& enters = f.add(58, 50);
    Player& stays = f.add(51, 51);
    Player& ghost = f.add(51, 52);
    f.death->ghosts.insert(ghost.guid().raw);
    f.pull();
    f.tw.advance(900ms);
    const auto seen = f.zones(1);
    TF_CHECK_EQ(seen.size(), 1u);
    if (seen.empty()) return;
    TF_CHECK(seen[0].shape == GroundShape::GROUND_CIRCLE && seen[0].style == GroundStyle::GROUND_DANGER);
    TF_CHECK_EQ(seen[0].caster, f.boss->guid().raw);
    TF_CHECK_EQ(seen[0].spell_id, 7001u);
    TF_CHECK(seen[0].x == 50.5f && seen[0].y == 50.5f && seen[0].size_a == 3.0f);
    TF_CHECK_EQ(seen[0].warn_ms, 1000u);
    TF_CHECK_EQ(seen[0].active_ms, 0u);
    TF_CHECK(f.combat->hits.empty());
    f.move(leaves, 57, 50);
    f.move(enters, 52, 50);
    f.tw.advance(1s);
    TF_CHECK_EQ(f.hits_on(leaves), 0u);
    TF_CHECK_EQ(f.hits_on(ghost), 0u);
    TF_CHECK_EQ(f.hits_on(enters), 1u);  // one blow, and it is over
    TF_CHECK_EQ(f.hits_on(stays), 1u);
    TF_CHECK_EQ(f.combat->hits[0].amount, 50u);  // 40 + 10 % of 100
    TF_CHECK(f.combat->hits[0].school == DamageSchool::shadow && f.combat->hits[0].spell_id == 7001);
    TF_CHECK(f.spells->has_aura(enters, 7002) && !f.spells->has_aura(leaves, 7002));
    TF_CHECK_EQ(f.service().fights().zone_count(), 0u);
}

TF_TEST(ground_zone_hurts_again_while_it_is_active_and_is_told_to_late_comers) {
    json script = still(R"({"action": "zone", "shape": "circle", "radius": 4, "warn_ms": 500, "active_ms": 3000, "tick_ms": 1000, "damage": 7, "style": "fire"})");
    BossFixture f("zone_active", script);
    Player& player = f.add(52, 50);
    Player& late = f.add(300, 300);
    f.pull();
    f.tw.advance(2s);
    TF_CHECK_EQ(f.zones(1).size(), 0u);
    f.move(late, 60, 50);
    f.tw.advance(350ms);
    const auto seen = f.zones(1);
    TF_CHECK_EQ(seen.size(), 1u);
    if (seen.empty()) return;
    TF_CHECK_EQ(seen[0].warn_ms, 0u);
    TF_CHECK(seen[0].active_ms > 1000 && seen[0].active_ms < 1600);  // what is left of it
    f.tw.advance(3s);
    TF_CHECK_EQ(f.hits_on(player), 3u);
    TF_CHECK_EQ(f.zones(1).size(), 0u);  // once
    TF_CHECK_EQ(f.clients[0].count(Opcode::SMSG_GROUND_ZONE_REMOVED), 0u);  // it ended by itself
}

// Niches: the rest of the room hurts.
TF_TEST(ground_zone_safe_hits_everybody_else) {
    BossFixture f("zone_safe", still(R"({"action": "zone", "shape": "circle", "radius": 2, "safe": true, "warn_ms": 500, "damage": 90,
        "at": [{"from": "home", "dx": 6}, {"from": "home", "dx": -6}]})"));
    Player& east = f.add(56, 50);
    Player& west = f.add(45, 51);
    Player& middle = f.add(50, 52);
    f.pull();
    f.tw.advance(800ms);
    TF_CHECK_EQ(f.hits_on(east) + f.hits_on(west), 0u);
    TF_CHECK_EQ(f.hits_on(middle), 1u);
    const auto seen = f.zones(0);
    TF_CHECK(seen.size() == 2 && seen[0].style == GroundStyle::GROUND_SAFE);
}

// Needles: a line with two arms that turns a step every half second.
TF_TEST(ground_zone_sweep_turns) {
    BossFixture f("zone_sweep", still(R"({"action": "zone", "shape": "line", "length": 10, "width": 2, "angle": 0, "arms": 2, "warn_ms": 300,
        "damage": 5, "sweep": {"steps": 3, "step_ms": 500, "angle": 45}})"));
    Player& east = f.add(56.5f, 50.5f);
    Player& west = f.add(44.5f, 50.5f);
    Player& south = f.add(50.5f, 56.5f);
    Player& southwest = f.add(46.5f, 46.5f);
    f.pull();
    f.tw.advance(450ms);
    TF_CHECK(f.hits_on(east) == 1 && f.hits_on(west) == 1 && f.hits_on(south) == 0);
    f.tw.advance(500ms);
    TF_CHECK_EQ(f.hits_on(southwest), 1u);
    f.tw.advance(500ms);
    TF_CHECK_EQ(f.hits_on(south), 1u);
    f.tw.advance(2s);
    TF_CHECK_EQ(f.combat->hits.size(), 4u);
    TF_CHECK_EQ(f.zones(0).size(), 6u);
}

// The tide: a band that moves.
TF_TEST(ground_zone_sweep_moves_and_grows) {
    BossFixture f("zone_tide", still(R"({"action": "zone", "shape": "circle", "radius": 1, "warn_ms": 100, "damage": 5, "style": "water",
        "sweep": {"steps": 3, "step_ms": 200, "dx": 3, "grow": 1}})"));
    f.add(52, 50);
    f.pull();
    f.tw.advance(1s);
    const auto seen = f.zones(0);
    TF_CHECK_EQ(seen.size(), 3u);
    if (seen.size() != 3) return;
    TF_CHECK(seen[0].x == 50.5f && seen[1].x == 53.5f && seen[2].x == 56.5f);
    TF_CHECK(seen[0].size_a == 1 && seen[2].size_a == 3);
}

TF_TEST(hazard_map_draws_its_tiles_one_after_the_other) {
    BossFixture f("hazard", still(R"({"action": "hazard_map", "anchor": "top_left", "at": {"x": 48, "y": 48}, "mode": "ping_pong", "times": 1,
        "warn_ms": 200, "step_ms": 400, "damage": 5, "style": "ink",
        "frames": [["#..", "..#"], [".#.", ".#."], ["..#", "#.."]]})"));
    f.terrain->blocked = [](float x, float y) { return x >= 50 && x < 51 && y >= 49 && y < 50; };
    Player& first = f.add(48.5f, 48.5f);
    Player& second = f.add(49.5f, 48.5f);
    f.pull();
    f.tw.advance(3s);
    TF_CHECK_EQ(f.hits_on(first), 1u);   // frames 1, 2, 3, 2: the round ends before the first one again
    TF_CHECK_EQ(f.hits_on(second), 2u);
    const auto seen = f.zones(0);
    TF_CHECK_EQ(seen.size(), 4u);
    if (seen.size() != 4) return;
    TF_CHECK(seen[0].shape == GroundShape::GROUND_TILES && seen[0].style == GroundStyle::GROUND_INK);
    TF_CHECK((seen[0].tiles == std::vector<std::pair<std::int32_t, std::int32_t>>{{48, 48}}));  // the wall is not drawn
    TF_CHECK((seen[1].tiles == std::vector<std::pair<std::int32_t, std::int32_t>>{{49, 48}, {49, 49}}));
}

TF_TEST(hazard_map_with_many_tiles_goes_in_several_messages) {
    json tiles = json::array();
    for (int i = 0; i < 20; ++i) tiles.push_back(std::string(20, '#'));
    json script = still("");
    script["phases"][0]["on_enter"] = {{{"action", "hazard_map"}, {"tiles", tiles}, {"warn_ms", 200}, {"damage", 5}}};
    BossFixture f("hazard_big", script);
    Player& player = f.add(52, 50);
    f.pull();
    f.tw.advance(100ms);
    const auto seen = f.zones(0);
    TF_CHECK(seen.size() == 2 && seen[0].tiles.size() == 255 && seen[1].tiles.size() == 145 && seen[0].zone_id != seen[1].zone_id);
    f.tw.advance(500ms);
    TF_CHECK_EQ(f.hits_on(player), 1u);
}

TF_TEST(push_drags_everybody_until_the_wall) {
    BossFixture f("push_all", still(R"({"action": "push", "direction": 0, "speed": 2, "warn_ms": 0, "duration_ms": 2000})"));
    f.terrain->blocked = [](float x, float) { return x >= 60; };
    Player& free = f.add(50, 52);
    Player& stopped = f.add(58.5f, 50);
    f.pull();
    f.tw.advance(3s);
    TF_CHECK(std::abs(free.position.x - 54.0f) < 0.25f && free.position.y == 52);
    TF_CHECK(stopped.position.x > 59.0f && stopped.position.x < 60.0f);
    TF_CHECK(f.zones(0).empty());  // without a shape there is nothing to draw
}

TF_TEST(push_away_and_toward_only_inside_its_shape) {
    BossFixture f("push_shape", still(R"({"action": "push", "shape": "circle", "radius": 4, "direction": "toward", "speed": 1, "warn_ms": 500, "duration_ms": 1000})"));
    Player& inside = f.add(53.5f, 50.5f);
    Player& outside = f.add(56, 50.5f);
    f.pull();
    f.tw.advance(450ms);
    TF_CHECK_EQ(inside.position.x, 53.5f);  // still the warning
    f.tw.advance(2s);
    TF_CHECK(std::abs(inside.position.x - 52.5f) < 0.15f);
    TF_CHECK_EQ(outside.position.x, 56.0f);
    TF_CHECK_EQ(f.zones(0).size(), 1u);
}

TF_TEST(zone_knockback_throws_away_from_the_centre) {
    BossFixture f("zone_knock", still(R"({"action": "zone", "shape": "circle", "radius": 3, "warn_ms": 100, "knockback": 4})"));
    Player& player = f.add(52.5f, 50.5f);
    f.pull();
    f.tw.advance(1s);
    TF_CHECK(std::abs(player.position.x - 56.5f) < 0.4f);
    TF_CHECK(f.combat->hits.empty());
}

TF_TEST(zone_places_by_mark_player_and_coordinates) {
    json script = still(R"({"action": "zone", "shape": "circle", "radius": 1, "damage": 1, "at": {"mark": "popa", "dy": 2}},
                           {"action": "zone", "shape": "circle", "radius": 1, "damage": 1, "at": {"x": 40, "y": 41}},
                           {"action": "zone", "shape": "circle", "radius": 1, "damage": 1, "at": "each_player"},
                           {"action": "zone", "shape": "circle", "radius": 1, "damage": 1, "at": {"mark": "no_existe"}},
                           {"action": "zone", "shape": "circle", "radius": 1, "damage": 1, "at": {"from": "boss", "distance": 5, "angle": 90, "count": 4}})");
    script["place"] = "poi_20_ruinas";
    BossFixture f("zone_places", script);
    f.terrain->marks["poi_20_ruinas/popa"] = {0, 47, 44, Facing::south};
    f.add(52, 50);
    f.add(48, 53);
    f.pull();
    f.tw.advance(100ms);
    const auto seen = f.zones(0);
    TF_CHECK_EQ(seen.size(), 8u);  // the mark that does not exist is left out
    if (seen.size() != 8) return;
    TF_CHECK(seen[0].x == 47 && seen[0].y == 46);
    TF_CHECK(seen[1].x == 40 && seen[1].y == 41);
    TF_CHECK(seen[2].x + seen[3].x == 100);
    TF_CHECK(std::abs(seen[4].x - 50.5f) < 0.01f && std::abs(seen[4].y - 55.5f) < 0.01f);
    TF_CHECK(std::abs(seen[6].x - 50.5f) < 0.01f && std::abs(seen[6].y - 45.5f) < 0.01f);
}

// A new phase takes away the areas of the one before, except the ones to keep.
TF_TEST(zone_of_a_phase_ends_with_it) {
    BossFixture f("zone_phase", json::parse(R"({"phases": [{"id": "a", "movement": "stay", "duration_ms": 1000, "on_enter": [
        {"action": "zone", "shape": "circle", "radius": 2, "warn_ms": 100, "active_ms": 60000, "damage": 1},
        {"action": "zone", "shape": "circle", "radius": 1, "warn_ms": 100, "active_ms": 60000, "damage": 1, "keep": true}]}, {"id": "b", "movement": "stay"}]})"));
    f.add(56, 50);
    f.pull();
    f.tw.advance(500ms);
    TF_CHECK_EQ(f.service().fights().zone_count(), 2u);
    f.tw.advance(700ms);
    TF_CHECK_EQ(f.service().fights().zone_count(), 1u);
    TF_CHECK_EQ(f.clients[0].count(Opcode::SMSG_GROUND_ZONE_REMOVED), 1u);
}
