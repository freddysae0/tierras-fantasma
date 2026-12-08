// Crafting (13 R12-R21): requirements, cast, series, success and failure,
// skill-ups and replay with the same seed.
#include "game/systems/s13_professions/tests/s13_fixture.hpp"
#include "tests/tf_test.hpp"

#include <algorithm>

using namespace tf;
using namespace tf::s13;
using namespace tf::s13::test;

namespace {

constexpr std::uint32_t kBleedingPotion = 501, kStuddedMace = 402, kMace = 104, kPotion = 304;

void learn_alchemy(Fixture& f) { TF_CHECK_EQ(f.learn(kAlchemy), code(ProfessionResult::PROF_OK)); }

std::size_t count(const std::vector<std::uint8_t>& codes, CraftResult result) {
    return static_cast<std::size_t>(std::count(codes.begin(), codes.end(), code(result)));
}

}  // namespace

TF_TEST(professions_craft_rejects_missing_reagents_station_tool_and_unknown_recipes) {
    Fixture f;
    TF_CHECK((f.craft(kBleedingPotion, 1)) == (std::vector<std::uint8_t>{code(CraftResult::CRAFT_UNKNOWN_RECIPE)}));
    learn_alchemy(f);
    f.inventory->items[kRue] = 1;  // the sage is missing
    TF_CHECK((f.craft(kBleedingPotion, 1)) == (std::vector<std::uint8_t>{code(CraftResult::CRAFT_MISSING_REAGENTS)}));  // case 8
    TF_CHECK_EQ(f.inventory->items[kRue], 1u);  // nothing consumed

    f.inventory->items[kSage] = 1;
    f.player->position.x += 20.0f;
    TF_CHECK((f.craft(kBleedingPotion, 1)) == (std::vector<std::uint8_t>{code(CraftResult::CRAFT_NO_STATION)}));  // case 9
    f.player->position.x -= 20.0f;
    f.combat->fighting = true;
    TF_CHECK((f.craft(kBleedingPotion, 1)) == (std::vector<std::uint8_t>{code(CraftResult::CRAFT_IN_COMBAT)}));
    f.combat->fighting = false;
    f.inventory->full = true;
    TF_CHECK((f.craft(kBleedingPotion, 1)) == (std::vector<std::uint8_t>{code(CraftResult::CRAFT_INV_FULL)}));
    f.inventory->full = false;

    TF_CHECK_EQ(f.learn(kBlacksmithing), code(ProfessionResult::PROF_OK));
    f.inventory->items[kStone] = 1;
    TF_CHECK((f.craft(401, 1)) == (std::vector<std::uint8_t>{code(CraftResult::CRAFT_NO_TOOL)}));  // no hammer
    TF_CHECK((f.craft(9999, 1)) == (std::vector<std::uint8_t>{code(CraftResult::CRAFT_UNKNOWN_RECIPE)}));
}

TF_TEST(professions_craft_one_unit_consumes_and_creates_in_a_cast) {
    Fixture f;
    learn_alchemy(f);
    f.inventory->items[kRue] = 1;
    f.inventory->items[kSage] = 1;
    f.client.take_received();
    f.client.send(Opcode::CMSG_CRAFT, [](ByteBuffer& b) {
        b.write_u32(kBleedingPotion);
        b.write_u8(1);
    });
    f.tw.tick();
    auto start = f.client.expect(Opcode::SMSG_CRAFT_START);
    TF_CHECK(start.has_value());
    TF_CHECK_EQ(f.inventory->items[kRue], 1u);  // nothing happens until the cast ends
    f.tw.advance(std::chrono::milliseconds(3000), std::chrono::milliseconds(100));
    const auto codes = f.results(Opcode::SMSG_CRAFT_RESULT);
    TF_CHECK_EQ(codes.size(), 1u);
    TF_CHECK_EQ(f.inventory->items[kRue], 0u);  // success or failure, one of each is gone
    TF_CHECK_EQ(f.inventory->items[kSage], 0u);
    if (!codes.empty() && codes[0] == code(CraftResult::CRAFT_OK)) {
        TF_CHECK_EQ(f.inventory->items[kPotion], 1u);
        TF_CHECK_EQ(f.crafted.size(), 1u);
        if (!f.crafted.empty()) {
            TF_CHECK_EQ(f.crafted[0].item_id, kPotion);
            TF_CHECK_EQ(f.crafted[0].content_level, std::uint8_t{5});
            TF_CHECK_EQ(f.crafted[0].difficulty_color, static_cast<std::uint8_t>(Difficulty::orange));
        }
    } else {
        TF_CHECK_EQ(f.inventory->items[kPotion], 0u);
        TF_CHECK(f.crafted.empty());
    }
}

TF_TEST(professions_craft_series_success_and_failure_account_for_every_material) {
    Fixture f;
    TF_CHECK_EQ(f.learn(kBlacksmithing), code(ProfessionResult::PROF_OK));
    f.state().professions[kBlacksmithing].skill = 15;  // studded mace needs 15
    f.state().recipes[kStuddedMace] = 0;
    f.inventory->items[kHammer] = 1;
    f.inventory->items[kCopperBar] = 100;
    f.inventory->items[kStone] = 100;
    const auto codes = f.craft(kStuddedMace, 20);
    const auto ok = count(codes, CraftResult::CRAFT_OK);
    const auto failed = count(codes, CraftResult::CRAFT_FAILED);
    TF_CHECK_EQ(ok + failed, 20u);
    TF_CHECK(ok > 0 && failed > 0);  // 75 % base: both happen in 20 tries with this seed
    TF_CHECK_EQ(f.inventory->items[kMace], static_cast<std::uint32_t>(ok));
    // Case 13: a failure loses 2 of the 3 bars and the stone; a success uses all.
    TF_CHECK_EQ(100 - f.inventory->items[kCopperBar], static_cast<std::uint32_t>(ok * 3 + failed * 2));
    TF_CHECK_EQ(100 - f.inventory->items[kStone], static_cast<std::uint32_t>(ok + failed));
    TF_CHECK_EQ(f.inventory->items[kHammer], 1u);  // R18: tools are never consumed
    TF_CHECK_EQ(f.crafted.size(), ok);
    TF_CHECK(f.professions->skill(*f.player, kBlacksmithing) > 15);
}

TF_TEST(professions_craft_series_stops_when_materials_run_out) {
    Fixture f;
    learn_alchemy(f);
    f.inventory->items[kRue] = 3;
    f.inventory->items[kSage] = 3;
    const auto codes = f.craft(kBleedingPotion, 5);  // case 17
    TF_CHECK_EQ(codes.size(), 4u);
    TF_CHECK_EQ(count(codes, CraftResult::CRAFT_OK) + count(codes, CraftResult::CRAFT_FAILED), 3u);
    TF_CHECK(!codes.empty() && codes.back() == code(CraftResult::CRAFT_MISSING_REAGENTS));
}

TF_TEST(professions_craft_moving_or_cancelling_consumes_nothing) {
    Fixture f;
    learn_alchemy(f);
    f.inventory->items[kRue] = 2;
    f.inventory->items[kSage] = 2;
    f.client.send(Opcode::CMSG_CRAFT, [](ByteBuffer& b) {
        b.write_u32(kBleedingPotion);
        b.write_u8(2);
    });
    f.tw.tick();
    f.player->position.x += 0.5f;  // case 10
    f.tw.tick();
    auto codes = f.results(Opcode::SMSG_CRAFT_RESULT);
    TF_CHECK((codes) == (std::vector<std::uint8_t>{code(CraftResult::CRAFT_INTERRUPTED)}));
    TF_CHECK_EQ(f.inventory->items[kRue], 2u);

    f.client.send(Opcode::CMSG_CRAFT, [](ByteBuffer& b) {
        b.write_u32(kBleedingPotion);
        b.write_u8(1);
    });
    f.tw.tick();
    f.client.send(Opcode::CMSG_CRAFT, [](ByteBuffer& b) {  // already casting
        b.write_u32(kBleedingPotion);
        b.write_u8(1);
    });
    f.client.send(Opcode::CMSG_CRAFT_CANCEL);
    f.tw.tick();
    codes = f.results(Opcode::SMSG_CRAFT_RESULT);
    TF_CHECK((codes) == ((std::vector<std::uint8_t>{code(CraftResult::CRAFT_BUSY), code(CraftResult::CRAFT_INTERRUPTED)})));
    f.tw.advance(std::chrono::seconds(5), std::chrono::milliseconds(100));
    TF_CHECK_EQ(f.inventory->items[kSage], 2u);
}

TF_TEST(professions_craft_skill_never_passes_the_rank_cap) {
    Fixture f;
    learn_alchemy(f);
    f.state().professions[kAlchemy].skill = 10;
    f.state().professions[kAlchemy].max_skill = 10;  // case 7: orange recipe, but capped
    f.inventory->items[kRue] = 5;
    f.inventory->items[kSage] = 5;
    f.craft(kBleedingPotion, 5);
    TF_CHECK_EQ(f.professions->skill(*f.player, kAlchemy), std::uint16_t{10});
    TF_CHECK(f.skill_ups.empty());
}

TF_TEST(professions_craft_same_seed_same_results) {
    auto run = [] {
        Fixture f;
        learn_alchemy(f);
        f.inventory->items[kRue] = 10;
        f.inventory->items[kSage] = 10;
        auto codes = f.craft(kBleedingPotion, 10);
        codes.push_back(static_cast<std::uint8_t>(f.professions->skill(*f.player, kAlchemy)));
        return codes;
    };
    TF_CHECK((run()) == (run()));  // case 16
}
