// System 08: talking to NPCs and creature queries (docs/sistemas/08-criaturas-y-pnj.md,
// R18 and test cases 17, 18, 23).
#include "game/systems/s08_creatures/tests/creatures_fakes.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::s08;
using namespace tf::s08::test;
using namespace std::chrono_literals;

namespace {

constexpr float kCentres = 0.35f + 0.4f;  // NPC radius + player radius

void hello(tf::test::FakeClient& client, ObjectGuid npc) {
    client.send(Opcode::CMSG_GOSSIP_HELLO, [&](ByteBuffer& b) { b.write_u64(npc.raw); });
}

void select(tf::test::FakeClient& client, ObjectGuid npc, std::uint8_t index) {
    client.send(Opcode::CMSG_GOSSIP_SELECT_OPTION, [&](ByteBuffer& b) {
        b.write_u64(npc.raw);
        b.write_u8(index);
    });
}

std::optional<GossipFailure> failure_of(tf::test::FakeClient& client) {
    auto packet = client.expect(Opcode::SMSG_GOSSIP_FAILED);
    if (!packet) return std::nullopt;
    ByteBuffer copy(std::span(packet->payload.data()));
    copy.read_u64();
    return static_cast<GossipFailure>(copy.read_u8().value_or(0xFF));
}

struct Menu {
    std::string text_key;
    std::vector<std::pair<std::uint8_t, std::string>> options;  // action, text_key
};

std::optional<Menu> menu_of(tf::test::FakeClient& client) {
    auto packet = client.expect(Opcode::SMSG_GOSSIP_MENU);
    if (!packet) return std::nullopt;
    ByteBuffer copy(std::span(packet->payload.data()));
    copy.read_u64();
    Menu menu;
    menu.text_key = copy.read_string().value_or("");
    const auto count = copy.read_u8().value_or(0);
    for (std::uint8_t i = 0; i < count; ++i) {
        copy.read_u8();
        const auto action = copy.read_u8().value_or(0xFF);
        menu.options.push_back({action, copy.read_string().value_or("")});
    }
    return menu;
}

}  // namespace

// Test case 17: a vendor at 4.0 opens, at 4.1 it does not; walking past 6 closes.
TF_TEST(creatures_gossip_vendor_range_and_close) {
    Fixture f;
    f.tw.tick();
    Creature& vendor = f.spawn(102, 0, 0);
    auto client = f.tw.connect();
    Player& player = f.tw.spawn_player(client, {.name = "Aldara", .faction = Faction::seal, .position = {0, 4.1f + kCentres, 0, Facing::south}});

    hello(client, vendor.guid());
    f.tw.tick();
    TF_CHECK(failure_of(client) == GossipFailure::GOSSIP_FAILED_TOO_FAR);

    f.move(player, 3.95f + kCentres, 0);
    f.tw.advance(1100ms);  // rate limit: 2 per second
    hello(client, vendor.guid());
    f.tw.tick();
    auto menu = menu_of(client);
    TF_CHECK(menu.has_value());
    if (menu) {
        TF_CHECK_EQ(menu->text_key, std::string("gossip.greeting.default"));
        TF_CHECK_EQ(menu->options.size(), 2u);  // quests and VENDOR (REPAIR is inside the vendor window)
        if (menu->options.size() == 2) {
            TF_CHECK(menu->options[0].first == static_cast<std::uint8_t>(GossipAction::GOSSIP_ACTION_QUEST_LIST));
            TF_CHECK(menu->options[1].first == static_cast<std::uint8_t>(GossipAction::GOSSIP_ACTION_OPEN_VENDOR));
        }
    }

    std::vector<GossipOptionSelected> selected;
    f.tw.world().events().subscribe<GossipOptionSelected>([&](const GossipOptionSelected& e) { selected.push_back(e); });
    select(client, vendor.guid(), 1);
    f.tw.tick();
    TF_CHECK_EQ(selected.size(), 1u);
    if (!selected.empty()) {
        TF_CHECK(selected[0].player == player.guid() && selected[0].npc == vendor.guid());
        TF_CHECK(selected[0].action == static_cast<std::uint8_t>(GossipAction::GOSSIP_ACTION_OPEN_VENDOR));
    }
    select(client, vendor.guid(), 5);
    f.tw.tick();
    TF_CHECK(failure_of(client) == GossipFailure::GOSSIP_FAILED_INVALID_OPTION);
    TF_CHECK(f.service().can_interact(player, vendor, NpcFlag::vendor));
    TF_CHECK(!f.service().can_interact(player, vendor, NpcFlag::banker));

    f.move(player, 5.9f + kCentres, 0);
    f.tw.advance(500ms);
    TF_CHECK_EQ(client.count(Opcode::SMSG_GOSSIP_CLOSE), 0u);
    f.move(player, 6.1f + kCentres, 0);
    f.tw.advance(500ms);
    TF_CHECK_EQ(client.count(Opcode::SMSG_GOSSIP_CLOSE), 1u);
}

// Test case 18: a Velo player cannot talk to a Sello vendor; neither to monsters.
TF_TEST(creatures_gossip_rejects_other_faction_hostiles_and_the_dead) {
    Fixture f;
    f.tw.tick();
    Creature& vendor = f.spawn(102, 0, 0);
    Creature& wolf = f.spawn(1, 0, 3, 5);
    Creature& spirit_healer = f.spawn(120, 3, 0);
    auto client = f.tw.connect();
    Player& player = f.tw.spawn_player(client, {.name = "Bran", .level = 30, .faction = Faction::veil, .position = {0, 1.5f, 1.5f, Facing::south}});

    hello(client, vendor.guid());
    f.tw.tick();
    TF_CHECK(failure_of(client) == GossipFailure::GOSSIP_FAILED_WRONG_FACTION);
    f.tw.advance(1100ms);
    hello(client, wolf.guid());
    f.tw.tick();
    TF_CHECK(failure_of(client) == GossipFailure::GOSSIP_FAILED_WRONG_FACTION);
    f.tw.advance(1100ms);
    hello(client, ObjectGuid::make(GuidType::creature, 999999));
    f.tw.tick();
    TF_CHECK(failure_of(client) == GossipFailure::GOSSIP_FAILED_NOT_FOUND);

    // A ghost talks only to the spirit healer (neutral).
    f.death->ghosts.insert(player.guid().raw);
    f.tw.advance(1100ms);
    hello(client, spirit_healer.guid());
    f.tw.tick();
    auto menu = menu_of(client);
    TF_CHECK(menu.has_value());
    if (menu) {
        TF_CHECK_EQ(menu->text_key, std::string("gossip.greeting.spirit_healer"));
        TF_CHECK(!menu->options.empty() &&
                 menu->options[0].first == static_cast<std::uint8_t>(GossipAction::GOSSIP_ACTION_SPIRIT_HEAL));
    }
    player.faction = Faction::seal;
    TF_CHECK(!f.service().can_interact(player, vendor, NpcFlag::vendor));  // dead
    f.death->ghosts.clear();
    TF_CHECK(f.service().can_interact(player, vendor, NpcFlag::vendor));
}

TF_TEST(creatures_gossip_close_option_and_rate_limit) {
    Fixture f;
    f.tw.tick();
    Creature& innkeeper = f.spawn(103, 0, 0);
    auto client = f.tw.connect();
    f.tw.spawn_player(client, {.name = "Aldara", .faction = Faction::seal, .position = {0, 1.5f, 0, Facing::south}});
    hello(client, innkeeper.guid());
    hello(client, innkeeper.guid());
    hello(client, innkeeper.guid());  // third in the same second: dropped
    f.tw.tick();
    TF_CHECK_EQ(client.count(Opcode::SMSG_GOSSIP_MENU), 2u);
    auto menu = menu_of(client);
    TF_CHECK(menu.has_value());
    if (menu) {
        // VENDOR + INNKEEPER + QUEST_GIVER from the flags, then the TEXT option of menu 2.
        TF_CHECK_EQ(menu->options.size(), 4u);
        TF_CHECK_EQ(menu->text_key, std::string("gossip.greeting.innkeeper"));
    }
    std::size_t events = 0;
    f.tw.world().events().subscribe<GossipOptionSelected>([&](const GossipOptionSelected&) { ++events; });
    select(client, innkeeper.guid(), 3);  // TEXT: nothing to open
    f.tw.tick();
    TF_CHECK_EQ(events, 0u);
}

TF_TEST(creatures_gossip_npc_in_combat_is_busy) {
    Fixture f;
    f.tw.tick();
    Creature& vendor = f.spawn(102, 0, 0);
    auto client = f.tw.connect();
    Player& player = f.tw.spawn_player(client, {.name = "Aldara", .faction = Faction::seal, .position = {0, 1.5f, 0, Facing::south}});
    f.tw.world().events().publish(DamageDealt{player.guid(), vendor.guid(), 1, DamageSchool::physical, 0, false});
    hello(client, vendor.guid());
    f.tw.tick();
    TF_CHECK(failure_of(client) == GossipFailure::GOSSIP_FAILED_NPC_BUSY);
}

// S68: the client paints the name by it, so it has to be what the AI does (R9).
TF_TEST(creatures_query_says_how_it_treats_players) {
    Fixture f;
    auto client = f.tw.connect();
    f.tw.spawn_player(client);
    const std::vector<std::pair<std::uint32_t, CreatureDisposition>> expected = {
        {1, CreatureDisposition::CREATURE_AGGRESSIVE},    // wolf
        {2, CreatureDisposition::CREATURE_DEFENSIVE},     // boar
        {3, CreatureDisposition::CREATURE_PASSIVE},       // deer
        {101, CreatureDisposition::CREATURE_AGGRESSIVE},  // guard
        {102, CreatureDisposition::CREATURE_DEFENSIVE},   // vendor
        {120, CreatureDisposition::CREATURE_PASSIVE},     // spirit healer
        {4242, CreatureDisposition::CREATURE_PASSIVE},    // does not exist
    };
    for (const auto& [entry, disposition] : expected) {
        client.send(Opcode::CMSG_CREATURE_QUERY, [entry = entry](ByteBuffer& b) { b.write_u32(entry); });
        f.tw.tick();
        auto reply = client.expect(Opcode::SMSG_CREATURE_QUERY_RESPONSE);
        TF_CHECK(reply.has_value());
        if (!reply) continue;
        ByteBuffer b(std::span(reply->payload.data()));
        TF_CHECK_EQ(b.read_u32().value_or(0), entry);
        b.read_u8();                                                     // found
        b.read_string(), b.read_string(), b.read_u8(), b.read_string();  // name, subname, type, family
        b.read_u8(), b.read_string(), b.read_f32(), b.read_u32();        // rank, sprite_key, combat_radius, npc_flags
        TF_CHECK_EQ(int(b.read_u8().value_or(0xFF)), int(disposition));
        TF_CHECK_EQ(b.remaining(), 0u);
    }
}

TF_TEST(creatures_query_returns_the_template) {
    Fixture f;
    auto client = f.tw.connect();
    f.tw.spawn_player(client);
    client.send(Opcode::CMSG_CREATURE_QUERY, [](ByteBuffer& b) { b.write_u32(12); });
    client.send(Opcode::CMSG_CREATURE_QUERY, [](ByteBuffer& b) { b.write_u32(4242); });
    f.tw.tick();
    auto found = client.expect(Opcode::SMSG_CREATURE_QUERY_RESPONSE);
    TF_CHECK(found.has_value());
    if (found) {
        ByteBuffer b(std::span(found->payload.data()));
        TF_CHECK_EQ(b.read_u32().value_or(0), 12u);
        TF_CHECK_EQ(b.read_u8().value_or(0), 1);
        TF_CHECK_EQ(b.read_string().value_or(""), std::string("El Cuélebre"));
        TF_CHECK_EQ(b.read_string().value_or(""), std::string("Serpiente alada"));
        TF_CHECK_EQ(b.read_u8().value_or(0), static_cast<std::uint8_t>(CreatureKind::giant));
        b.read_string();
        TF_CHECK_EQ(b.read_u8().value_or(0), 3);  // boss
    }
    auto missing = client.expect(Opcode::SMSG_CREATURE_QUERY_RESPONSE);
    TF_CHECK(missing.has_value());
    if (missing) {
        ByteBuffer b(std::span(missing->payload.data()));
        b.read_u32();
        TF_CHECK_EQ(b.read_u8().value_or(9), 0);
    }

    for (int i = 0; i < 25; ++i) client.send(Opcode::CMSG_CREATURE_QUERY, [](ByteBuffer& b) { b.write_u32(1); });
    f.tw.advance(1100ms);
    TF_CHECK(client.count(Opcode::SMSG_CREATURE_QUERY_RESPONSE) <= 20u);
}
