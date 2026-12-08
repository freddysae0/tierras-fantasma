// Movement v2 (run with Shift, slower in water): the cases of the
// "proposed_v2" section of shared/protocol/movement_cases.json, which the
// Godot client also passes. Map: '.' land, '~' swimmable water, else blocked.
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

json load_v2() {
    std::ifstream file(std::string(TF_SHARED_DIR) + "/protocol/movement_cases.json");
    if (!file) return json();
    auto all = json::parse(file, nullptr, false);
    return all.is_object() && all.contains("proposed_v2") ? all["proposed_v2"] : json();
}

char tile_at(const std::vector<std::string>& rows, int x, int y) {
    if (y < 0 || y >= static_cast<int>(rows.size())) return '#';
    const auto& row = rows[static_cast<std::size_t>(y)];
    if (x < 0 || x >= static_cast<int>(row.size())) return '#';
    return row[static_cast<std::size_t>(x)];
}

}  // namespace

TF_TEST(movement_v2_constants_match_the_cases_file) {
    const auto v2 = load_v2();
    TF_CHECK(v2.is_object());
    if (!v2.is_object()) return;
    TF_CHECK(std::abs(v2["run_factor"].get<float>() - movement::kRunFactor) < 1e-6f);
    TF_CHECK(std::abs(v2["swim_factor"].get<float>() - movement::kSwimFactor) < 1e-6f);
}

TF_TEST(movement_v2_cases_give_the_expected_positions) {
    const auto v2 = load_v2();
    if (!v2.is_object()) {
        TF_CHECK(false);
        return;
    }
    const auto rows = v2["map"].get<std::vector<std::string>>();
    const movement::WalkableFn walkable = [&rows](int x, int y) {
        const char c = tile_at(rows, x, y);
        return c == '.' || c == '~';
    };
    int checked = 0;
    for (const auto& c : v2["cases"]) {
        movement::Vec2 position{c["start"][0].get<float>(), c["start"][1].get<float>()};
        const float base_speed = c["speed"].get<float>();
        for (const auto& input : c["inputs"]) {
            const auto direction = input[0].get<std::uint8_t>();
            const auto flags = input[1].get<std::uint8_t>();
            // Swimming: the tile under the centre of the position at the start of the tick.
            const bool swimming = tile_at(rows, static_cast<int>(std::floor(position.x)),
                                          static_cast<int>(std::floor(position.y))) == '~';
            position = movement::step(position, direction, movement::tick_speed(base_speed, flags, swimming), walkable);
        }
        const float ex = c["expected"][0].get<float>();
        const float ey = c["expected"][1].get<float>();
        if (std::abs(position.x - ex) > 0.0001f || std::abs(position.y - ey) > 0.0001f) {
            tf::test::report_failure(__FILE__, __LINE__,
                                     "case " + c["name"].get<std::string>() + ": got (" + std::to_string(position.x) +
                                         ", " + std::to_string(position.y) + ")");
        }
        ++checked;
    }
    TF_CHECK(checked >= 5);
}
