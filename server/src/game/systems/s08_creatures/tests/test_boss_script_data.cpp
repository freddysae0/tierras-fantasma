// Boss scripts as data: what is accepted, and what a wrong one says. The
// format is explained in server/data/s08_creatures/scripts/README.md.
#include "game/systems/s08_creatures/boss_script.hpp"
#include "game/core/content.hpp"
#include "game/systems/s08_creatures/creature_data.hpp"
#include "tests/tf_test.hpp"

#include <algorithm>
#include <string>
#include <vector>

using namespace tf;
using namespace tf::s08;
using nlohmann::json;

namespace {

std::vector<std::string> problems_of(const std::string& text) {
    const json data = json::parse(text);
    ScriptReferences known;
    known.creature = [](std::uint32_t entry) { return entry == 1; };
    known.spell = [](std::uint32_t id) { return id == 7001; };
    std::vector<std::string> errors;
    const auto script = parse_script("nao", data, known, errors);
    TF_CHECK_EQ(script.has_value(), errors.empty());
    return errors;
}

// A script whose only timer has this action.
std::string with_action(const std::string& action) {
    return R"({"phases": [{"id": "uno", "timers": [{"every_ms": 1000, "actions": [)" + action + "]}]}]}";
}

void check_problem(const std::string& action, const std::string& expected) {
    const auto errors = problems_of(with_action(action));
    const std::string full = "script nao: phases[0].timers[0].actions[0]" + expected;
    const bool found = std::find(errors.begin(), errors.end(), full) != errors.end();
    if (!found) std::printf("    wanted '%s', got '%s'\n", full.c_str(), errors.empty() ? "" : errors.front().c_str());
    TF_CHECK(found);
}

}  // namespace

TF_TEST(boss_script_wrong_actions_say_what_and_where) {
    check_problem(R"({"action": "baila"})", ".action: there is no 'baila' (cast, summon, say, zone, push, shield_until_dead, set_phase, enrage, hazard_map)");
    check_problem(R"({"action": "cast"})", ".spell_id: missing");
    check_problem(R"({"action": "cast", "spell_id": 5})", ".spell_id: there is no spell 5 in s06_spells/spells");
    check_problem(R"({"action": "summon", "entry": 77})", ".entry: there is no creature 77");
    check_problem(R"({"action": "say", "text": ""})", ".text: must have between 1 and 255 bytes");
    check_problem(R"({"action": "set_phase", "phase": "dos"})", ".phase: there is no phase 'dos'");
    check_problem(R"({"action": "enrage"})", ": needs damage_pct, haste_pct or both");
    check_problem(R"({"action": "zone", "shape": "circle", "radio": 3, "damage": 5})", ".radio: unknown field");
    check_problem(R"({"action": "zone", "shape": "circle", "damage": 5})", ".radius: missing");
    check_problem(R"({"action": "zone", "shape": "circle", "radius": 400, "damage": 5})", ".radius: must be between 0 and 128 (it is 400)");
    check_problem(R"({"action": "zone", "shape": "ring", "radius": 3, "inner_radius": 4, "damage": 5})", ".inner_radius: must be below radius");
    check_problem(R"({"action": "zone", "shape": "circle", "radius": 3})", ": does nothing: needs damage, damage_pct, aura or knockback");
    check_problem(R"({"action": "zone", "shape": "circle", "radius": 3, "damage": 5, "at": {"mark": "a", "x": 1, "y": 1}})",
                  ".at: a place is from, mark or x and y (one of the three)");
    check_problem(R"({"action": "push", "speed": 2, "duration_ms": 500})", ".direction: missing (degrees, \"away\" or \"toward\")");
    check_problem(R"({"action": "hazard_map", "damage": 5, "tiles": ["##x"]})", ".tiles[0]: only '#' (marked tile) and '.' or space (free tile)");
    check_problem(R"({"action": "shield_until_dead", "group": "remeros"})", ".group: no summon uses the group 'remeros'");
}

TF_TEST(boss_script_wrong_phases_and_timers_say_where) {
    const auto has = [](const std::vector<std::string>& errors, const std::string& text) {
        return std::any_of(errors.begin(), errors.end(), [&](const auto& e) { return e == "script nao: " + text; });
    };
    TF_CHECK(has(problems_of("{}"), "phases: at least one phase is needed"));
    TF_CHECK(has(problems_of(R"({"phases": [{"id": "a"}, {"id": "a"}]})"), "phases[1].id: 'a' is repeated"));
    TF_CHECK(has(problems_of(R"({"phases": [{"id": "a", "health_below_pct": 50}]})"),
                 "phases[0].health_below_pct: the fight starts in the first phase: health cannot ask for it"));
    TF_CHECK(has(problems_of(R"({"phases": [{"id": "a", "duration_ms": 5000}]})"), "phases[0].duration_ms: the last phase needs next"));
    TF_CHECK(has(problems_of(R"({"phases": [{"id": "a", "timers": [{"actions": []}]}]})"),
                 "phases[0].timers[0]: needs at_ms, every_ms or both"));
    TF_CHECK(problems_of(R"({"phases": [{"id": "a"}]})").empty());
}

// The real files: the example of the folder has every action.
TF_TEST(boss_script_the_real_ones_load) {
    ContentStore content{TF_DATA_DIR};
    ContentFiles files;
    TF_CHECK(read_content_files(content, files));
    TF_CHECK(files.scripts.contains("ejemplo"));
    CreatureData data;
    std::vector<std::string> errors;
    TF_CHECK(data.load(files, errors));
    for (const auto& error : errors) std::printf("    %s\n", error.c_str());
    TF_CHECK_EQ(data.script_count(), files.scripts.size());
    const auto text = files.scripts["ejemplo"].dump();
    for (const char* action : {"cast", "summon", "say", "zone", "push", "shield_until_dead", "set_phase", "enrage", "hazard_map"}) {
        TF_CHECK(text.find("\"action\":\"" + std::string(action) + "\"") != std::string::npos);
    }
}

TF_TEST(creature_spells_and_script_of_a_template_are_checked) {
    ContentStore content{TF_DATA_DIR};
    ContentFiles files;
    read_content_files(content, files);
    json row = files.templates["templates"][0];
    row["entry"] = 9000;
    row["script"] = "ninguno";
    row["spells"] = {{{"spell_id", 5}, {"cooldown_ms", 0}}, {{"spell_id", 7001}, {"cooldown_ms", 0}, {"target", "self"}}};
    files.templates["templates"].push_back(row);
    CreatureData data;
    std::vector<std::string> errors;
    TF_CHECK(!data.load(files, errors));
    const auto has = [&](const std::string& text) { return std::find(errors.begin(), errors.end(), text) != errors.end(); };
    TF_CHECK(has("creature 9000: there is no script ninguno.json in s08_creatures/scripts"));
    TF_CHECK(has("creature 9000: spells[0]: there is no spell 5 in s06_spells/spells"));
    TF_CHECK(has("creature 9000: spells[1]: a spell with target_type SELF goes with target self, and the others do not"));
}
