// Corpse loot (docs/sistemas/12-botin.md, R6-R15 and test cases 4, 5, 6, 8):
// CreatureKilled -> window -> take item / money / all -> LootCleared.
#include "game/systems/s12_loot/tests/s12_fakes.hpp"

using namespace tf;
using namespace tf::test;
using namespace tf::test::s12;

namespace {

void open(FakeClient& client, const Creature& corpse) {
    client.send(Opcode::CMSG_LOOT, [&](ByteBuffer& b) { b.write_u64(corpse.guid().raw); });
}

void take(FakeClient& client, std::uint32_t loot_id, std::uint8_t slot, std::uint32_t request = 1) {
    client.send(Opcode::CMSG_AUTOSTORE_LOOT_ITEM, [&](ByteBuffer& b) {
        b.write_u32(request);
        b.write_u32(loot_id);
        b.write_u8(slot);
    });
}

}  // namespace

TF_TEST(loot_corpse_killed_creature_has_loot_for_the_tapper_and_sparkles_for_it) {
    Fixture f;
    auto client = f.tw.connect();
    auto& hunter = f.tw.spawn_player(client, {.name = "Aldara", .position = {0, 11.0f, 10.0f}});
    auto& wolf = f.add_wolf();
    f.kill(wolf, &hunter);

    const auto* loot = f.service().loot_of(wolf.guid());
    TF_CHECK(loot != nullptr);
    if (!loot) return;
    TF_CHECK_EQ(loot->slots.size(), std::size_t(2));  // the quest item needs the quest
    TF_CHECK_EQ(loot->money, std::uint64_t(7));       // money_min/max of creature_template (08)
    TF_CHECK(f.service().is_lootable_by(wolf.guid(), hunter));

    auto sparkle = first(client, Opcode::SMSG_LOOT_AVAILABLE);
    TF_CHECK_EQ(sparkle.payload.read_u64().value_or(0), wolf.guid().raw);
    TF_CHECK_EQ(static_cast<int>(sparkle.payload.read_u8().value_or(9)), 1);
}

// Its enemy died while the connection was down: back in its body, it can open it.
TF_TEST(loot_corpse_sparkles_again_for_whoever_comes_back) {
    Fixture f;
    auto client = f.tw.connect();
    auto stranger_client = f.tw.connect();
    auto& hunter = f.tw.spawn_player(client, {.name = "Aldara", .position = {0, 11.0f, 10.0f}});
    auto& stranger = f.tw.spawn_player(stranger_client, {.name = "Bran", .position = {0, 11.0f, 10.0f}});
    auto& wolf = f.add_wolf();
    f.kill(wolf, &hunter);
    client.take_received();
    stranger_client.take_received();
    f.tw.world().events().publish(PlayerEnteredWorld{hunter.guid(), false, true});
    f.tw.world().events().publish(PlayerEnteredWorld{stranger.guid(), false, true});
    auto sparkle = client.expect(Opcode::SMSG_LOOT_AVAILABLE);
    TF_CHECK(sparkle.has_value());
    if (sparkle) TF_CHECK_EQ(sparkle->payload.read_u64().value_or(0), wolf.guid().raw);
    TF_CHECK(!stranger_client.expect(Opcode::SMSG_LOOT_AVAILABLE).has_value());
}

TF_TEST(loot_corpse_quest_items_drop_only_with_the_quest) {
    Fixture f;
    auto quests = std::make_shared<FakeQuests>();
    quests->active.insert(77);
    f.tw.world().services().provide<IQuests>(quests);
    auto client = f.tw.connect();
    auto& hunter = f.tw.spawn_player(client, {.name = "Aldara"});
    auto& wolf = f.add_wolf();
    f.kill(wolf, &hunter);
    const auto* loot = f.service().loot_of(wolf.guid());
    TF_CHECK(loot && loot->slots.size() == 3);
}

TF_TEST(loot_corpse_only_the_tapper_opens_it_and_only_within_2_tiles) {
    Fixture f;
    auto owner_client = f.tw.connect();
    auto other_client = f.tw.connect();
    auto& owner = f.tw.spawn_player(owner_client, {.name = "Aldara", .position = {0, 13.0f, 10.0f}});
    f.tw.spawn_player(other_client, {.name = "Bran", .position = {0, 10.5f, 10.0f}});
    auto& wolf = f.add_wolf();
    f.kill(wolf, &owner);

    open(other_client, wolf);
    f.tw.tick();
    TF_CHECK(read_response(first(other_client, Opcode::SMSG_LOOT_RESPONSE)).result == LootResult::LOOT_NO_RIGHTS);

    open(owner_client, wolf);  // 3 tiles away
    f.tw.tick();
    TF_CHECK(read_response(first(owner_client, Opcode::SMSG_LOOT_RESPONSE)).result == LootResult::LOOT_TOO_FAR);

    owner.position.x = 12.0f;  // 2 tiles
    open(owner_client, wolf);
    f.tw.tick();
    auto window = read_response(first(owner_client, Opcode::SMSG_LOOT_RESPONSE));
    TF_CHECK(window.result == LootResult::LOOT_OK);
    TF_CHECK(window.loot_id != 0);
    TF_CHECK_EQ(window.money, 7u);
    TF_CHECK_EQ(window.items.size(), std::size_t(2));
    if (window.items.size() == 2) {
        TF_CHECK_EQ(window.items[0].entry, 601u);
        TF_CHECK_EQ(window.items[0].count, 2u);
    }

    f.death->dead.insert(owner.guid().raw);  // dead players cannot loot
    open(owner_client, wolf);
    f.tw.tick();
    TF_CHECK(read_response(first(owner_client, Opcode::SMSG_LOOT_RESPONSE)).result == LootResult::LOOT_DEAD);
}

TF_TEST(loot_corpse_take_item_goes_to_inventory_publishes_item_looted_and_cannot_be_taken_twice) {
    Fixture f;
    auto client = f.tw.connect();
    auto& hunter = f.tw.spawn_player(client, {.name = "Aldara", .position = {0, 11.0f, 10.0f}});
    auto& wolf = f.add_wolf();
    f.kill(wolf, &hunter);
    open(client, wolf);
    f.tw.tick();
    const auto loot_id = read_response(first(client, Opcode::SMSG_LOOT_RESPONSE)).loot_id;

    take(client, loot_id, 0);
    take(client, loot_id, 0, 2);  // same slot again in the same tick
    f.tw.tick();
    TF_CHECK_EQ(f.inventory->count_item(hunter, 601), 2u);
    TF_CHECK_EQ(f.looted.size(), std::size_t(1));
    if (!f.looted.empty()) {
        TF_CHECK(f.looted[0].source == wolf.guid());
        TF_CHECK_EQ(f.looted[0].item_id, 601u);
    }
    auto removed = first(client, Opcode::SMSG_LOOT_REMOVED);
    TF_CHECK_EQ(removed.payload.read_u32().value_or(0), loot_id);
    TF_CHECK_EQ(static_cast<int>(removed.payload.read_u8().value_or(9)), 0);
    TF_CHECK(failed_result(first(client, Opcode::SMSG_LOOT_ACTION_FAILED)) == LootResult::LOOT_ALREADY_TAKEN);
}

TF_TEST(loot_corpse_full_bags_keep_the_entry_available) {
    Fixture f;
    auto client = f.tw.connect();
    auto& hunter = f.tw.spawn_player(client, {.name = "Aldara", .position = {0, 11.0f, 10.0f}});
    f.inventory->capacity[hunter.guid().raw] = 1;  // the 2 teeth do not fit
    auto& wolf = f.add_wolf();
    f.kill(wolf, &hunter);
    open(client, wolf);
    f.tw.tick();
    const auto loot_id = read_response(first(client, Opcode::SMSG_LOOT_RESPONSE)).loot_id;

    take(client, loot_id, 0);
    f.tw.tick();
    TF_CHECK(failed_result(first(client, Opcode::SMSG_LOOT_ACTION_FAILED)) == LootResult::LOOT_INV_FULL);
    const auto* loot = f.service().loot_of(wolf.guid());
    TF_CHECK(loot && loot->slots[0].state == LootSlotState::LOOT_SLOT_AVAILABLE);
    TF_CHECK_EQ(f.inventory->count_item(hunter, 601), 0u);
}

TF_TEST(loot_corpse_money_and_loot_all_then_release_clears_the_corpse) {
    Fixture f;
    auto client = f.tw.connect();
    auto& hunter = f.tw.spawn_player(client, {.name = "Aldara", .position = {0, 11.0f, 10.0f}});
    auto& wolf = f.add_wolf();
    f.kill(wolf, &hunter);
    open(client, wolf);
    f.tw.tick();
    const auto loot_id = read_response(first(client, Opcode::SMSG_LOOT_RESPONSE)).loot_id;

    client.send(Opcode::CMSG_LOOT_MONEY, [&](ByteBuffer& b) {
        b.write_u32(1);
        b.write_u32(loot_id);
    });
    f.tw.tick();
    TF_CHECK_EQ(f.money->money(hunter), std::uint64_t(7));
    auto notify = first(client, Opcode::SMSG_LOOT_MONEY_NOTIFY);
    TF_CHECK_EQ(notify.payload.read_u32().value_or(0), 7u);
    TF_CHECK_EQ(client.count(Opcode::SMSG_LOOT_MONEY_CLEARED), std::size_t(1));

    client.send(Opcode::CMSG_AUTOLOOT_ALL, [&](ByteBuffer& b) { b.write_u32(loot_id); });
    f.tw.tick();
    TF_CHECK_EQ(f.inventory->count_item(hunter, 601), 2u);
    TF_CHECK_EQ(f.inventory->count_item(hunter, 407), 1u);
    TF_CHECK(f.cleared.empty());  // the window is still open
    TF_CHECK(!f.service().is_lootable_by(wolf.guid(), hunter));

    client.send(Opcode::CMSG_LOOT_RELEASE, [&](ByteBuffer& b) { b.write_u32(loot_id); });
    f.tw.tick();
    TF_CHECK_EQ(client.count(Opcode::SMSG_LOOT_RELEASE), std::size_t(1));
    TF_CHECK_EQ(f.cleared.size(), std::size_t(1));
    if (!f.cleared.empty()) {
        TF_CHECK(f.cleared[0].corpse == wolf.guid());
        TF_CHECK(!f.cleared[0].expired);
    }
    TF_CHECK(f.creatures->looted_corpses.size() == 1 && f.creatures->looted_corpses[0] == wolf.guid());
    TF_CHECK(f.service().loot_of(wolf.guid()) == nullptr);
}

TF_TEST(loot_corpse_window_closes_when_walking_away_and_loot_expires) {
    Fixture f;
    auto client = f.tw.connect();
    auto& hunter = f.tw.spawn_player(client, {.name = "Aldara", .position = {0, 11.0f, 10.0f}});
    auto& wolf = f.add_wolf();
    f.kill(wolf, &hunter);
    open(client, wolf);
    f.tw.tick();
    const auto loot_id = read_response(first(client, Opcode::SMSG_LOOT_RESPONSE)).loot_id;

    hunter.position.x = 13.5f;  // more than 3 tiles
    f.tw.tick();
    TF_CHECK_EQ(client.count(Opcode::SMSG_LOOT_RELEASE), std::size_t(1));
    take(client, loot_id, 0);
    f.tw.tick();
    TF_CHECK(failed_result(first(client, Opcode::SMSG_LOOT_ACTION_FAILED)) == LootResult::LOOT_NOT_OPEN);
    TF_CHECK(f.cleared.empty());  // not empty: it stays until it expires

    f.tw.advance(std::chrono::milliseconds(f.service().config().corpse_ms));
    TF_CHECK_EQ(f.cleared.size(), std::size_t(1));
    if (!f.cleared.empty()) TF_CHECK(f.cleared[0].expired);
    TF_CHECK(f.creatures->looted_corpses.empty());  // expired, not looted: 08 keeps its own timer
    TF_CHECK(f.service().loot_of(wolf.guid()) == nullptr);
}

TF_TEST(loot_corpse_without_tapper_or_drops_is_cleared_at_once) {
    Fixture f;
    auto& wolf = f.add_wolf();
    f.kill(wolf, nullptr);
    TF_CHECK_EQ(f.cleared.size(), std::size_t(1));
    TF_CHECK(f.service().loot_of(wolf.guid()) == nullptr);

    auto client = f.tw.connect();
    auto& hunter = f.tw.spawn_player(client, {.name = "Aldara"});
    f.creatures->infos[kWolfEntry].loot_id = 0;  // no table and no money
    f.creatures->infos[kWolfEntry].money_max = 0;
    auto& other = f.add_wolf();
    f.kill(other, &hunter);
    TF_CHECK_EQ(f.cleared.size(), std::size_t(2));
}

TF_TEST(loot_corpse_group_members_at_death_share_the_right) {
    Fixture f;
    auto social = std::make_shared<FakeSocial>();
    f.tw.world().services().provide<ISocial>(social);
    auto a = f.tw.connect();
    auto b = f.tw.connect();
    auto c = f.tw.connect();
    auto& tapper = f.tw.spawn_player(a, {.name = "Aldara", .position = {0, 11.0f, 10.0f}});
    auto& friend_ = f.tw.spawn_player(b, {.name = "Bran", .position = {0, 11.0f, 10.0f}});
    auto& late = f.tw.spawn_player(c, {.name = "Cadoc", .position = {0, 11.0f, 10.0f}});
    social->group_of[tapper.guid().raw] = 1;
    social->group_of[friend_.guid().raw] = 1;
    auto& wolf = f.add_wolf();
    f.kill(wolf, &tapper);
    social->group_of[late.guid().raw] = 1;  // joined after the death (R27)

    open(b, wolf);
    open(c, wolf);
    f.tw.tick();
    TF_CHECK(read_response(first(b, Opcode::SMSG_LOOT_RESPONSE)).result == LootResult::LOOT_OK);
    TF_CHECK(read_response(first(c, Opcode::SMSG_LOOT_RESPONSE)).result == LootResult::LOOT_NO_RIGHTS);
}

TF_TEST(loot_corpse_never_more_than_16_entries_with_money) {
    Fixture f;
    auto error = f.service().tables().add_file(nlohmann::json::parse(R"({ "tables": [ { "loot_id": 9002, "entries": [
        { "reference": 9003, "chance": 100000, "max": 20 } ] }, { "loot_id": 9003, "entries": [ { "item": 600, "chance": 100000 } ] } ] })"),
                                               "fixture2");
    TF_CHECK_EQ(error, std::string());
    f.creatures->infos[kWolfEntry].loot_id = 9002;
    auto client = f.tw.connect();
    auto& hunter = f.tw.spawn_player(client, {.name = "Aldara"});
    auto& wolf = f.add_wolf();
    f.kill(wolf, &hunter);
    const auto* loot = f.service().loot_of(wolf.guid());
    TF_CHECK(loot && loot->slots.size() == 15 && loot->money == 7);
}
