// The movement rule must give exactly the positions in
// shared/protocol/movement_cases.json. The Godot client (Movement.step in
// client/world/movement.gd) runs the same cases, so both sides are proven to
// move a character the same way (docs/sistemas/21-movimiento-y-visibilidad.md, R1-R4).
#include "game/systems/s21_movement/movement_rule.hpp"
#include "tests/tf_test.hpp"

#include <nlohmann/json.hpp>

#include <cmath>
#include <fstream>
#include <string>
#include <vector>

using namespace tf;
using nlohmann::json;

namespace {

json load_cases() {
    std::ifstream file(std::string(TF_SHARED_DIR) + "/protocol/movement_cases.json");
    if (!file) return json();
    return json::parse(file, nullptr, false);
}

// The ASCII map: '.' walkable, anything else blocked; outside the map, blocked.
movement::WalkableFn ascii_map(const std::vector<std::string>& rows) {
    return [rows](int tile_x, int tile_y) {
        if (tile_y < 0 || tile_y >= static_cast<int>(rows.size())) return false;
        const auto& row = rows[static_cast<std::size_t>(tile_y)];
        if (tile_x < 0 || tile_x >= static_cast<int>(row.size())) return false;
        return row[static_cast<std::size_t>(tile_x)] == '.';
    };
}

}  // namespace

TF_TEST(movement_cases_file_matches_the_rule_constants) {
    const auto cases = load_cases();
    TF_CHECK(cases.is_object());
    if (!cases.is_object()) return;
    TF_CHECK(std::abs(cases["tick_seconds"].get<float>() - movement::kTickSeconds) < 1e-6f);
    TF_CHECK(std::abs(cases["feet_half_width"].get<float>() - movement::kFeetHalfWidth) < 1e-6f);
    TF_CHECK(std::abs(cases["feet_half_height"].get<float>() - movement::kFeetHalfHeight) < 1e-6f);
}

TF_TEST(movement_cases_give_the_expected_positions) {
    const auto cases = load_cases();
    if (!cases.is_object()) {
        TF_CHECK(false);
        return;
    }
    const auto walkable = ascii_map(cases["map"].get<std::vector<std::string>>());
    int checked = 0;
    for (const auto& c : cases["cases"]) {
        movement::Vec2 position{c["start"][0].get<float>(), c["start"][1].get<float>()};
        const float speed = c["speed"].get<float>();
        for (const auto& input : c["inputs"]) {
            position = movement::step(position, input.get<std::uint8_t>(), speed, walkable);
        }
        const float ex = c["expected"][0].get<float>();
        const float ey = c["expected"][1].get<float>();
        const bool ok = std::abs(position.x - ex) <= 0.0001f && std::abs(position.y - ey) <= 0.0001f;
        if (!ok) {
            tf::test::report_failure(__FILE__, __LINE__,
                                     "case " + c["name"].get<std::string>() + ": got (" + std::to_string(position.x) +
                                         ", " + std::to_string(position.y) + ")");
        }
        ++checked;
    }
    TF_CHECK_EQ(checked, 7);
}

TF_TEST(movement_rule_ignores_invalid_directions) {
    const auto open = [](int, int) { return true; };
    const movement::Vec2 start{5.0f, 5.0f};
    const auto moved = movement::step(start, 9, 4.0f, open);
    TF_CHECK(moved.x == start.x && moved.y == start.y);
}

TF_TEST(movement_facing_follows_the_direction) {
    // Wire values: 0 down, 1 left, 2 right, 3 up (like Movement.facing_for).
    TF_CHECK_EQ(int(movement::facing_for(1, 0)), 3);
    TF_CHECK_EQ(int(movement::facing_for(5, 3)), 0);
    TF_CHECK_EQ(int(movement::facing_for(2, 0)), 2);
    TF_CHECK_EQ(int(movement::facing_for(3, 0)), 2);
    TF_CHECK_EQ(int(movement::facing_for(4, 0)), 2);
    TF_CHECK_EQ(int(movement::facing_for(6, 0)), 1);
    TF_CHECK_EQ(int(movement::facing_for(7, 0)), 1);
    TF_CHECK_EQ(int(movement::facing_for(8, 0)), 1);
    TF_CHECK_EQ(int(movement::facing_for(0, 2)), 2);  // still: keeps facing
}
