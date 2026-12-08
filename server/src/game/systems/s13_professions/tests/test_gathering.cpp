// Gathering nodes (13 R22-R25, 12-botin.md R28-R31): placement by seed,
// requirements, Vigor, depletion and respawn, events for 04 and 21.
#include "game/systems/s13_professions/tests/s13_fixture.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::s13;
using namespace tf::s13::test;

namespace {
constexpr std::uint32_t kCopperVein = 1, kRueNode = 3;
}

TF_TEST(professions_gather_nodes_are_placed_by_seed_and_shown_to_21) {
    Fixture a, b;
    const auto nodes_a = a.professions->gather_nodes(0);
    const auto nodes_b = b.professions->gather_nodes(0);
    TF_CHECK_EQ(nodes_a.size(), 14u);  // the three areas of nodes.json
    TF_CHECK_EQ(nodes_a.size(), nodes_b.size());
    for (std::size_t i = 0; i < nodes_a.size() && i < nodes_b.size(); ++i) {
        TF_CHECK_EQ(nodes_a[i].node_type, nodes_b[i].node_type);
        TF_CHECK_EQ(nodes_a[i].position.x, nodes_b[i].position.x);
        TF_CHECK_EQ(nodes_a[i].position.y, nodes_b[i].position.y);
    }
    TF_CHECK_EQ(a.visibility->shown.size(), nodes_a.size());
    TF_CHECK_EQ(a.spawned.size(), nodes_a.size());
    if (!nodes_a.empty()) {
        TF_CHECK(nodes_a[0].guid.type() == GuidType::game_object);
        const auto* display = a.impl().node(nodes_a[0].guid)->get<ObjectDisplay>();
        TF_CHECK(display && display->object_type == 3 && display->template_id == nodes_a[0].node_type);
    }
}

TF_TEST(professions_gather_requires_profession_skill_tool_and_range) {
    Fixture f;
    GatherNode* vein = f.go_to_node(kCopperVein);
    TF_CHECK(vein != nullptr);
    if (!vein) return;
    TF_CHECK_EQ(f.gather(*vein), code(GatherResult::GATHER_NOT_LEARNED));
    TF_CHECK_EQ(f.learn(kMining, f.trainers[kMining]), code(ProfessionResult::PROF_NO_TRAINER));  // trainer far now
    f.state().professions[kMining] = LearnedProfession{1, 75, 1, 0};
    TF_CHECK_EQ(f.gather(*vein), code(GatherResult::GATHER_NO_TOOL));  // R25: no pick, no mining
    f.inventory->items[kPick] = 1;
    f.player->position.x += 5.0f;
    TF_CHECK_EQ(f.gather(*vein), code(GatherResult::GATHER_TOO_FAR));
    f.player->position.x -= 5.0f;
    f.state().vigor = 1;
    TF_CHECK_EQ(f.gather(*vein), code(GatherResult::GATHER_NO_VIGOR));
    TF_CHECK(f.inventory->items[kCopperOre] == 0);

    f.client.send(Opcode::CMSG_GATHER, [](ByteBuffer& b) { b.write_u64(12345); });
    f.tw.tick();
    auto codes = f.results(Opcode::SMSG_GATHER_RESULT);
    TF_CHECK(!codes.empty() && codes.back() == code(GatherResult::GATHER_NO_NODE));
}

TF_TEST(professions_gather_gives_items_spends_vigor_and_raises_skill) {
    Fixture f;
    GatherNode* vein = f.go_to_node(kCopperVein);
    if (!vein) {
        TF_CHECK(false);
        return;
    }
    f.state().professions[kMining] = LearnedProfession{1, 75, 1, 0};
    f.inventory->items[kPick] = 1;
    TF_CHECK_EQ(f.gather(*vein), code(GatherResult::GATHER_OK));
    TF_CHECK(f.inventory->items[kCopperOre] >= 1 && f.inventory->items[kCopperOre] <= 3);
    TF_CHECK_EQ(f.professions->vigor(*f.player), std::uint16_t{98});
    TF_CHECK_EQ(f.professions->skill(*f.player, kMining), std::uint16_t{2});  // orange: always +1
    TF_CHECK_EQ(f.skill_ups.size(), 1u);
    TF_CHECK(!f.gathered.empty());
    if (!f.gathered.empty()) {
        TF_CHECK_EQ(f.gathered[0].item_id, kCopperOre);
        TF_CHECK_EQ(f.gathered[0].node_entry, kCopperVein);
        TF_CHECK_EQ(f.gathered[0].content_level, std::uint8_t{5});
        TF_CHECK_EQ(f.gathered[0].difficulty_color, static_cast<std::uint8_t>(Difficulty::orange));
    }
}

TF_TEST(professions_gather_node_disappears_and_reappears) {
    Fixture f;
    GatherNode* vein = f.go_to_node(kCopperVein);
    if (!vein) {
        TF_CHECK(false);
        return;
    }
    f.state().professions[kMining] = LearnedProfession{1, 75, 1, 0};
    f.inventory->items[kPick] = 1;
    const auto charges = vein->charges;
    TF_CHECK(charges >= 2 && charges <= 3);
    for (int i = 0; i < charges; ++i) TF_CHECK_EQ(f.gather(*vein), code(GatherResult::GATHER_OK));
    TF_CHECK(!vein->active);
    TF_CHECK(!f.despawned.empty() && f.despawned.back() == vein->guid());
    TF_CHECK(!f.visibility->shown.contains(vein->guid().raw));
    TF_CHECK_EQ(f.gather(*vein), code(GatherResult::GATHER_DEPLETED));

    f.spawned.clear();
    f.tw.advance(std::chrono::seconds(301), std::chrono::milliseconds(1000));  // respawn_seconds 300
    TF_CHECK(vein->active);
    TF_CHECK(!f.spawned.empty() && f.spawned.back() == vein->guid());
    TF_CHECK(f.visibility->shown.contains(vein->guid().raw));
}

TF_TEST(professions_gather_moving_interrupts_and_herbs_need_no_tool) {
    Fixture f;
    GatherNode* rue = f.go_to_node(kRueNode);
    if (!rue) {
        TF_CHECK(false);
        return;
    }
    f.state().professions[kHerbalism] = LearnedProfession{1, 75, 1, 0};
    f.client.send(Opcode::CMSG_GATHER, [&](ByteBuffer& b) { b.write_u64(rue->guid().raw); });
    f.tw.tick();
    TF_CHECK(f.client.expect(Opcode::SMSG_GATHER_START).has_value());
    f.player->position.y += 0.5f;  // moves
    f.tw.tick();
    auto codes = f.results(Opcode::SMSG_GATHER_RESULT);
    TF_CHECK(!codes.empty() && codes.back() == code(GatherResult::GATHER_INTERRUPTED));
    TF_CHECK_EQ(f.inventory->items[kRue], 0u);
    TF_CHECK_EQ(f.professions->vigor(*f.player), std::uint16_t{100});

    // With the sickle the cast is 10 % shorter (R25); without it, it still works.
    f.inventory->items[kSickle] = 1;
    f.client.send(Opcode::CMSG_GATHER, [&](ByteBuffer& b) { b.write_u64(rue->guid().raw); });
    f.tw.tick();
    auto start = f.client.expect(Opcode::SMSG_GATHER_START);
    TF_CHECK(start.has_value());
    if (start) {
        start->payload.read_u64();
        TF_CHECK_EQ(start->payload.read_u32().value_or(0), 2700u);
    }
    f.tw.advance(std::chrono::milliseconds(2800), std::chrono::milliseconds(100));
    codes = f.results(Opcode::SMSG_GATHER_RESULT);
    TF_CHECK(!codes.empty() && codes.back() == code(GatherResult::GATHER_OK));
    TF_CHECK(f.inventory->items[kRue] >= 1);
}

TF_TEST(professions_gather_full_bags_keep_the_node_and_the_vigor) {
    Fixture f;
    GatherNode* rue = f.go_to_node(kRueNode);
    if (!rue) {
        TF_CHECK(false);
        return;
    }
    f.state().professions[kHerbalism] = LearnedProfession{1, 75, 1, 0};
    f.inventory->full = true;
    TF_CHECK_EQ(f.gather(*rue), code(GatherResult::GATHER_INV_FULL));
    TF_CHECK(rue->active);
    TF_CHECK_EQ(f.professions->vigor(*f.player), std::uint16_t{100});
}

TF_TEST(professions_gather_vigor_regenerates_over_time) {
    Fixture f(default_spec(), "Professions.RngSeed = 42\nProfessions.VigorRegenMs = 1000\n");
    f.state().vigor = 90;
    f.tw.advance(std::chrono::seconds(5), std::chrono::milliseconds(100));
    TF_CHECK_EQ(f.professions->vigor(*f.player), std::uint16_t{95});
    f.tw.advance(std::chrono::seconds(20), std::chrono::milliseconds(100));
    TF_CHECK_EQ(f.professions->vigor(*f.player), std::uint16_t{100});  // never above the maximum
}
