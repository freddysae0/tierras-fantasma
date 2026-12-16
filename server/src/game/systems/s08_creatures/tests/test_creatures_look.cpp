// The look of the NPCs (S36 of odd/tasks/calidad-del-juego.md): what
// creature_templates.json says reaches the client in SMSG_OBJECT_CREATE.
#include "game/core/contracts/s08_creatures.hpp"
#include "game/systems/s21_movement/tests/movement_test_helpers.hpp"
#include "game/systems/s08_creatures/creature_data.hpp"
#include "tests/support/test_world.hpp"
#include "tests/tf_test.hpp"

#include <array>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <set>

using namespace tf;
using namespace tf::s08;

namespace {

nlohmann::json read_json(const std::filesystem::path& path) {
    std::ifstream in(path);
    return nlohmann::json::parse(in);
}

nlohmann::json read_data(const std::string& name) {
    return read_json(std::filesystem::path(TF_DATA_DIR) / "s08_creatures" / name);
}

ContentFiles real_files() {
    return {read_data("creature_templates.json"), read_data("creature_ranks.json"), read_data("creature_damage.json"),
            read_data("gossip_menus.json"), read_data("creature_spawns.json"), read_data("../s06_spells/trainers.json")};
}

// The options a race has for a slot (shared/data/characters.json).
int options(const nlohmann::json& characters, int race_id, const char* slot) {
    for (const auto& race : characters.at("races")) {
        if (race.at("race_id") == race_id) return race.at("appearance").at(slot).get<int>();
    }
    return 0;
}

}  // namespace

TF_TEST(creatures_npcs_are_sent_with_the_look_of_their_template) {
    // Marta, Inés, Brígida, Morgana, Ragnhild, the Plañidera, Leonor and Sancha.
    const std::set<std::uint32_t> women{102, 106, 112, 114, 115, 120, 1302, 1305};
    const auto characters = read_json(std::filesystem::path(TF_SHARED_DATA_DIR) / "characters.json");
    const auto templates = read_data("creature_templates.json");

    tf::test::TestWorld tw({"s08_creatures", "s21_movement"});
    TF_CHECK(tw.installed_ok());
    auto& creatures = *tw.world().services().get<ICreatures>();
    tw.tick();
    auto client = tw.connect();
    Player& player = tw.spawn_player(client, {.name = "Aldara", .position = {0, 100, 100, Facing::south}});
    tw.world().events().publish(PlayerEnteredWorld{player.guid(), false});
    tw.tick();

    std::set<std::uint32_t> women_seen;
    int npcs = 0;
    for (const auto& row : templates.at("templates")) {
        const auto entry = row.at("entry").get<std::uint32_t>();
        if (creatures.info(entry)->npc_flags == 0) continue;
        ++npcs;
        client.take_received();
        Creature* npc = creatures.spawn(entry, {0, 103, 100, Facing::south});
        const auto packet = client.expect(Opcode::SMSG_OBJECT_CREATE);
        TF_CHECK(packet.has_value());
        if (!packet) continue;
        const auto create = tf::test::s21::read_create(*packet);
        TF_CHECK_EQ(create.template_id, entry);

        if (create.body_type == 1) women_seen.insert(entry);
        if (women.contains(entry)) TF_CHECK_EQ(int(create.beard), 0);
        // With race_id 0 the client draws an orc for the Velo and a human for the rest.
        TF_CHECK_EQ(int(create.race_id), 0);
        const int race = npc->faction == Faction::veil ? 5 : 1;
        const std::array<std::pair<const char*, int>, 6> look{{{"body_type", create.body_type},
                                                               {"skin_tone", create.skin_tone},
                                                               {"head", create.head},
                                                               {"hair_style", create.hair_style},
                                                               {"hair_color", create.hair_color},
                                                               {"beard", create.beard}}};
        TF_CHECK(row.contains("appearance"));
        for (const auto& [slot, value] : look) {
            TF_CHECK(value < options(characters, race, slot));
            if (row.contains("appearance")) TF_CHECK_EQ(value, row["appearance"].value(slot, -1));
        }
        creatures.despawn(npc->guid());
    }
    TF_CHECK(npcs >= 17);
    TF_CHECK(women_seen == women);
}

TF_TEST(creatures_data_rejects_an_npc_without_a_look) {
    auto change_vendor = [](auto change) {
        auto files = real_files();
        for (auto& t : files.templates["templates"]) {
            if (t["entry"] == 102) change(t);
        }
        CreatureData data;
        std::vector<std::string> errors;
        return data.load(files, errors);
    };
    TF_CHECK(change_vendor([](nlohmann::json&) {}));
    TF_CHECK(!change_vendor([](nlohmann::json& t) { t.erase("appearance"); }));
    TF_CHECK(!change_vendor([](nlohmann::json& t) { t["appearance"].erase("body_type"); }));
    TF_CHECK(!change_vendor([](nlohmann::json& t) { t["appearance"]["body_type"] = 2; }));
}
