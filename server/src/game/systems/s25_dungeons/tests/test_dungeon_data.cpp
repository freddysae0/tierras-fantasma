// The format of a dungeon (server/data/s25_dungeons/README.md) and what is
// checked before anybody goes in.
#include "game/core/content.hpp"
#include "game/systems/s25_dungeons/tests/dungeon_fixture.hpp"
#include "game/systems/s25_dungeons/dungeon_data.hpp"

#include <filesystem>
#include <fstream>
#include <set>

using namespace tf;
using namespace tf::s25;
using nlohmann::json;

namespace {

json test_dungeon() {
    std::ifstream in(std::filesystem::path(TF_DATA_DIR) / "s25_dungeons/test/prueba.json");
    return json::parse(in);
}

std::string parse_error(const json& data) {
    std::string error;
    TF_CHECK(!parse_dungeon("prueba", data, error).has_value());
    return error;
}

bool mentions(const std::string& text, const std::string& what) { return text.find(what) != std::string::npos; }

struct Checker {
    tf::test::TestWorld tw{{"s22_worldgen"}};

    std::string operator()(const std::string& folder, const std::string& key, const json& data) {
        std::string error;
        const auto dungeon = parse_dungeon(key, data, error);
        if (!dungeon) return error;
        Floors::load(*tw.world().services().get<ITerrain>(), *dungeon, folder + "/" + key + ".json", error);
        return error;
    }
};

}  // namespace

TF_TEST(dungeon_data_reads_packs_bosses_and_doors) {
    std::string error;
    const auto dungeon = parse_dungeon("prueba", test_dungeon(), error);
    TF_CHECK_EQ(error, std::string());
    TF_CHECK(dungeon.has_value());
    if (!dungeon) return;
    TF_CHECK_EQ(dungeon->id, 64u);
    TF_CHECK_EQ(dungeon->packs.at(0).creatures.size(), 2u);
    TF_CHECK_EQ(dungeon->bosses.size(), 2u);
    TF_CHECK_EQ(dungeon->bosses[0].checkpoint, std::string("after_giant"));
    TF_CHECK_EQ(dungeon->doors.at("vault").corners.size(), 4u);
    TF_CHECK_EQ(dungeon->closed_at_start(), dungeon->door_bit("vault"));
}

TF_TEST(dungeon_data_that_does_not_fit_together_is_refused_with_its_reason) {
    auto data = test_dungeon();
    data["bosses"][0].erase("seals");
    TF_CHECK(mentions(parse_error(data), "seals"));
    data = test_dungeon();
    data["bosses"][0]["opens"] = {"cellar"};
    TF_CHECK(mentions(parse_error(data), "cellar"));
    data = test_dungeon();
    data["id"] = 65;
    TF_CHECK(mentions(parse_error(data), "id"));
    data = test_dungeon();
    data["doors"].erase("hall");
    TF_CHECK(mentions(parse_error(data), "hall"));
    data = test_dungeon();
    data.erase("zone_id");
    TF_CHECK(!parse_error(data).empty());
}

TF_TEST(dungeon_data_that_cannot_be_finished_is_refused) {
    Checker check;
    TF_CHECK_EQ(check("s25_dungeons/test", "prueba", test_dungeon()), std::string());

    auto data = test_dungeon();
    data["bosses"][0]["opens"] = json::array();  // nothing opens the vault: its boss is out of reach
    TF_CHECK(mentions(check("s25_dungeons/test", "prueba", data), "serpent"));
    data = test_dungeon();
    data["bosses"][0]["seals"] = {"vault"};  // the wrong door: the room stays open
    TF_CHECK(mentions(check("s25_dungeons/test", "prueba", data), "do not close"));
    data = test_dungeon();
    data["bosses"][0]["checkpoint"] = "nowhere";
    TF_CHECK(mentions(check("s25_dungeons/test", "prueba", data), "nowhere"));
}

// Every dungeon of the game, as soon as its file exists.
TF_TEST(dungeon_data_of_the_game_can_be_played) {
    Checker check;
    const auto root = std::filesystem::path(TF_DATA_DIR) / "s25_dungeons";
    std::set<std::uint32_t> entries;
    const auto creatures = ContentStore(TF_DATA_DIR).load_merged("s08_creatures/creature_templates.json").value();  // as the server
    for (const auto& row : creatures.at("templates")) entries.insert(row.at("entry").get<std::uint32_t>());
    std::set<std::uint32_t> ids;
    for (const auto& file : std::filesystem::directory_iterator(root)) {
        if (file.path().extension() != ".json") continue;
        std::ifstream in(file.path());
        const auto data = json::parse(in);
        const auto error = check("s25_dungeons", file.path().stem().string(), data);
        TF_CHECK_EQ(error, std::string());
        TF_CHECK(ids.insert(data.value("id", 0u)).second);
        std::string ignored;
        const auto dungeon = parse_dungeon("", data, ignored);
        if (!dungeon) continue;
        for (const auto& boss : dungeon->bosses) TF_CHECK(entries.contains(boss.spot.entry));
        for (const auto& pack : dungeon->packs) {
            for (const auto& creature : pack.creatures) TF_CHECK(entries.contains(creature.entry));
        }
    }
}

TF_TEST(dungeon_group_size_rules_make_it_easier_with_fewer_players) {
    std::ifstream in(std::filesystem::path(TF_DATA_DIR) / "s25_dungeons/rules/group_size.json");
    std::string error;
    const auto rules = parse_group_size(json::parse(in), error);
    TF_CHECK_EQ(error, std::string());
    TF_CHECK(rules.has_value());
    if (!rules) return;
    for (std::uint8_t rank = 0; rank <= 4; ++rank) {
        const auto& scale = rules->of_rank(rank);
        for (std::size_t i = 1; i < kMaxGroup; ++i) {
            TF_CHECK(scale.health[i] > scale.health[i - 1]);
            TF_CHECK(scale.damage[i] > scale.damage[i - 1]);
        }
    }
}
