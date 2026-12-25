// S1: spells as data, validated at startup (R1, R2, R23).
#include "game/systems/s06_spells/spell_data.hpp"
#include "game/systems/s06_spells/tests/spells_fixture.hpp"

#include <algorithm>
#include <fstream>
#include <random>

using namespace tf;
using namespace tf::spells;
using nlohmann::json;

TF_TEST(spells_data_real_content_installs_and_has_6_to_10_spells_per_class) {
    test::TestWorld tw({"s06_spells"});
    TF_CHECK(tw.installed_ok());
    auto* spells = tw.world().services().get<ISpells>();
    TF_CHECK(spells != nullptr);

    // The class books in the data (levels 1-20, not counting talents and hidden helpers).
    SpellBook book;
    std::vector<std::string> errors;
    ContentStore content(TF_DATA_DIR);
    for (const auto& file : content.list("s06_spells/spells")) book.add_file(*content.load(file), errors);
    for (const auto& problem : book.validate()) errors.push_back(problem);
    for (const auto& error : errors) std::cerr << "    " << error << '\n';
    TF_CHECK(errors.empty());
    for (int class_id = 1; class_id <= 10; ++class_id) {
        int count = 0;
        for (const auto& [id, spell] : book.all()) {
            if (spell.class_id == class_id && id % 1000 < 500 && spell.spell_level <= 20) ++count;
        }
        TF_CHECK(count >= 6 && count <= 10);
        // Talent rows of levels 10 and 20: three options each.
        for (std::uint8_t row = 0; row < 2; ++row) {
            for (std::uint8_t column = 0; column < 3; ++column) TF_CHECK(book.talent(static_cast<std::uint8_t>(class_id), row, column) != nullptr);
        }
    }
    for (int race_id = 1; race_id <= 8; ++race_id) {
        const auto created = book.learn_on_create(0, static_cast<std::uint8_t>(race_id));
        TF_CHECK_EQ(created.size(), 1u);  // exactly its racial
    }
}

TF_TEST(spells_data_rejects_trigger_cycles_and_bad_references) {
    SpellBook book;
    std::vector<std::string> errors;
    book.add_file(json::parse(R"({"spells": [
        {"spell_id": 1, "target_type": "SELF", "effects": [{"type": "TRIGGER_SPELL", "trigger_spell_id": 2}]},
        {"spell_id": 2, "target_type": "SELF", "effects": [{"type": "TRIGGER_SPELL", "trigger_spell_id": 1}]},
        {"spell_id": 3, "target_type": "SELF", "effects": [{"type": "TRIGGER_SPELL", "trigger_spell_id": 99}]},
        {"spell_id": 4, "target_type": "ENEMY", "effects": [{"type": "SCHOOL_DAMAGE", "base_points": 1}]},
        {"spell_id": 5, "target_type": "SELF", "duration_ms": 1000, "effects": [{"type": "APPLY_AURA", "aura": "PERIODIC_DAMAGE"}]}
    ]})"), errors);
    TF_CHECK(errors.empty());
    const auto problems = book.validate();
    auto mentions = [&](const std::string& text) {
        return std::any_of(problems.begin(), problems.end(), [&](const std::string& p) { return p.find(text) != std::string::npos; });
    };
    TF_CHECK(mentions("spell 1: TRIGGER_SPELL cycle"));
    TF_CHECK(mentions("spell 3: trigger_spell_id 99 does not exist"));
    TF_CHECK(mentions("spell 4: a targeted spell needs a range"));
    TF_CHECK(mentions("spell 5: periodic aura without period_ms"));
}

// An effect that does nothing is a mistake of the data: better not to start.
TF_TEST(spells_data_rejects_effects_the_engine_does_not_do) {
    SpellBook book;
    std::vector<std::string> errors;
    book.add_file(json::parse(R"({"spells": [
        {"spell_id": 1, "effects": [{"type": "SUMMON", "base_points": 1}]},
        {"spell_id": 2, "effects": [{"type": "SCRIPT"}]},
        {"spell_id": 3, "duration_ms": 1000, "effects": [{"type": "APPLY_AURA", "aura": "STANCE"}]},
        {"spell_id": 4, "duration_ms": 1000, "effects": [{"type": "APPLY_AURA", "aura": "DETECT_STEALTH"}]},
        {"spell_id": 5, "duration_ms": 1000, "effects": [{"type": "APPLY_AURA", "aura": "MOD_RESISTANCE", "base_points": 5}]},
        {"spell_id": 6, "duration_ms": 1000, "effects": [{"type": "APPLY_AURA", "aura": "MECHANIC_IMMUNITY"}]},
        {"spell_id": 7, "duration_ms": 1000, "effects": [{"type": "APPLY_AURA", "aura": "MOD_RESISTANCE", "school": "FROST", "base_points": 5}]}
    ]})"), errors);
    TF_CHECK(errors.empty());
    const auto problems = book.validate();
    auto mentions = [&](const std::string& text) {
        return std::any_of(problems.begin(), problems.end(), [&](const std::string& p) { return p.find(text) != std::string::npos; });
    };
    for (int id = 1; id <= 4; ++id) TF_CHECK(mentions("spell " + std::to_string(id) + ": the engine does not do"));
    TF_CHECK(mentions("spell 5: MOD_RESISTANCE needs a magic school"));
    TF_CHECK(mentions("spell 6: MECHANIC_IMMUNITY without mechanics"));
    TF_CHECK(!mentions("spell 7"));
}

TF_TEST(spells_data_unknown_names_are_errors) {
    SpellBook book;
    std::vector<std::string> errors;
    book.add_file(json::parse(R"({"spells": [{"spell_id": 7, "school": "LIGHTNING", "effects": [{"type": "BOOM"}]}]})"), errors);
    TF_CHECK_EQ(errors.size(), 2u);
}

TF_TEST(spells_data_invalid_content_stops_the_install) {
    const auto dir = std::filesystem::temp_directory_path() / ("tf_s06_bad_" + std::to_string(std::random_device{}()));
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir / "s06_spells" / "spells");
    {
        std::ofstream(dir / "s06_spells" / "spells" / "bad.json")
            << R"({"spells": [{"spell_id": 1, "target_type": "SELF", "effects": [{"type": "TRIGGER_SPELL", "trigger_spell_id": 1}]}]})";
        std::ofstream(dir / "s06_spells" / "trainers.json") << R"({"trainers": []})";
        std::ofstream(dir / "s06_spells" / "texts_es.json") << R"({"1": {"name": "x"}})";
    }
    test::TestWorld tw({"s06_spells"}, "World.DataDir = " + dir.generic_string() + "\n");
    TF_CHECK(!tw.installed_ok());
    std::filesystem::remove_all(dir);
}
