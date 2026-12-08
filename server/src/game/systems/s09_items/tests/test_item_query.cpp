// CMSG_ITEM_QUERY -> SMSG_ITEM_QUERY_RESPONSE (docs/sistemas/09-objetos.md,
// "Mensajes cliente-servidor"): the client caches templates like in WoW.
#include "game/systems/s09_items/tests/items_test_support.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::test::s09;

namespace {

void query(test::FakeClient& client, std::uint32_t entry) {
    client.send(Opcode::CMSG_ITEM_QUERY, [entry](ByteBuffer& b) { b.write_u32(entry); });
}

struct QueryResponse {
    std::uint32_t entry = 0;
    bool found = false;
    std::string name, description;
    std::uint8_t quality = 0, item_class = 0, item_subclass = 0, inventory_type = 0;
    std::uint16_t item_level = 0;
    std::uint32_t damage_min = 0, damage_max = 0, max_durability = 0, sell_price = 0;
    std::vector<std::pair<std::uint8_t, std::int32_t>> stats;
    std::string icon_key;
    bool fully_read = false;
};

// Reads the packet in the order of shared/protocol/opcodes/09-items.json.
QueryResponse parse(Packet& packet) {
    auto& b = packet.payload;
    QueryResponse r;
    r.entry = b.read_u32().value_or(0);
    r.found = b.read_u8().value_or(0) == 1;
    r.name = b.read_string().value_or("");
    r.description = b.read_string().value_or("");
    r.quality = b.read_u8().value_or(0);
    r.item_class = b.read_u8().value_or(0);
    r.item_subclass = b.read_u8().value_or(0);
    r.inventory_type = b.read_u8().value_or(0);
    r.item_level = b.read_u16().value_or(0);
    b.read_u8();   // required_level
    b.read_u32();  // allowed_classes
    b.read_u32();  // allowed_races
    b.read_u8();   // bonding
    b.read_u32();  // max_stack
    b.read_u16();  // max_count
    b.read_u8();   // unique_equipped
    b.read_u8();   // bag_slots
    b.read_u32();  // buy_price
    r.sell_price = b.read_u32().value_or(0);
    b.read_u32();  // armor
    b.read_u32();  // block
    r.damage_min = b.read_u32().value_or(0);
    r.damage_max = b.read_u32().value_or(0);
    b.read_u32();  // weapon_speed_ms
    r.max_durability = b.read_u32().value_or(0);
    const auto n = b.read_u8().value_or(0);
    for (int i = 0; i < n; ++i) {
        const auto type = b.read_u8().value_or(0);
        r.stats.emplace_back(type, b.read_i32().value_or(0));
    }
    r.icon_key = b.read_string().value_or("");
    b.read_u32();  // display_id
    r.fully_read = b.read_u32().has_value() && b.remaining() == 0;  // flags, and nothing after
    return r;
}

}  // namespace

TF_TEST(items_query_returns_the_visible_template) {
    test::TestWorld tw({"s09_items"});
    auto client = tw.connect();
    tw.spawn_player(client);
    query(client, 140);
    tw.tick();
    auto packet = client.expect(Opcode::SMSG_ITEM_QUERY_RESPONSE);
    TF_CHECK(packet.has_value());
    if (!packet) return;
    const auto r = parse(*packet);
    const ItemInfo* info = items_of(tw).info(140);
    TF_CHECK(r.fully_read);
    TF_CHECK_EQ(r.entry, 140u);
    TF_CHECK(r.found);
    TF_CHECK_EQ(r.name, info->name);
    TF_CHECK_EQ(r.quality, 2);
    TF_CHECK_EQ(r.item_class, 2);
    TF_CHECK_EQ(r.inventory_type, 13);
    TF_CHECK_EQ(r.item_level, info->item_level);
    TF_CHECK_EQ(r.damage_min, info->damage_min);
    TF_CHECK_EQ(r.sell_price, info->sell_price);
    TF_CHECK_EQ(r.stats.size(), info->stats.size());
    TF_CHECK_EQ(r.icon_key, info->icon_key);
}

TF_TEST(items_query_for_unknown_entry_says_not_found) {
    test::TestWorld tw({"s09_items"});
    auto client = tw.connect();
    tw.spawn_player(client);
    query(client, 424242);
    tw.tick();
    auto packet = client.expect(Opcode::SMSG_ITEM_QUERY_RESPONSE);
    TF_CHECK(packet.has_value());
    if (!packet) return;
    const auto r = parse(*packet);
    TF_CHECK(r.fully_read);
    TF_CHECK_EQ(r.entry, 424242u);
    TF_CHECK(!r.found);
    TF_CHECK(r.name.empty());
}

TF_TEST(items_query_is_limited_to_twenty_per_second) {
    test::TestWorld tw({"s09_items"});
    auto client = tw.connect();
    tw.spawn_player(client);
    for (int i = 0; i < 25; ++i) query(client, 100);
    tw.tick();
    TF_CHECK_EQ(client.count(Opcode::SMSG_ITEM_QUERY_RESPONSE), 20u);
    client.take_received();

    tw.advance(std::chrono::milliseconds(1000));
    query(client, 100);
    tw.tick();
    TF_CHECK_EQ(client.count(Opcode::SMSG_ITEM_QUERY_RESPONSE), 1u);
}

TF_TEST(items_query_rejects_malformed_and_out_of_world) {
    test::TestWorld tw({"s09_items"});
    auto outsider = tw.connect();  // not in the world: dropped by the session state
    query(outsider, 100);
    tw.tick();
    TF_CHECK_EQ(outsider.count(Opcode::SMSG_ITEM_QUERY_RESPONSE), 0u);

    auto client = tw.connect();
    tw.spawn_player(client);
    client.send(Opcode::CMSG_ITEM_QUERY);  // no entry
    client.send(Opcode::CMSG_ITEM_QUERY, [](ByteBuffer& b) {
        b.write_u32(100);
        b.write_u8(1);  // trailing garbage
    });
    tw.tick();
    TF_CHECK_EQ(client.count(Opcode::SMSG_ITEM_QUERY_RESPONSE), 0u);
}
