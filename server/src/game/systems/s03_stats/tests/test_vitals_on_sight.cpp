// Whoever starts seeing a unit gets its real health and resource at once
// (03 R16 with the real visibility of 21; S4 of odd/tasks/calidad-del-juego.md).
#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/systems/s21_movement/tests/movement_test_helpers.hpp"
#include "tests/tf_test.hpp"

#include <algorithm>
#include <memory>

using namespace tf;
using namespace tf::test::s21;

namespace {

struct Vitals {
    std::uint64_t guid = 0;
    std::uint32_t health = 0, max_health = 0;
    std::uint8_t power_type = 0;
    std::uint32_t power = 0, max_power = 0;
};

Vitals read_vitals(const Packet& packet) {
    ByteBuffer b(std::span(packet.payload.data()));
    Vitals v;
    v.guid = b.read_u64().value_or(0);
    v.health = b.read_u32().value_or(0);
    v.max_health = b.read_u32().value_or(0);
    v.power_type = b.read_u8().value_or(0);
    v.power = b.read_u32().value_or(0);
    v.max_power = b.read_u32().value_or(0);
    return v;
}

// Vitals of `unit` received after its SMSG_OBJECT_CREATE: the client drops
// those of units it does not know yet.
std::vector<Vitals> vitals_after_create(const std::vector<Packet>& packets, ObjectGuid unit) {
    std::vector<Vitals> out;
    bool created = false;
    for (const auto& p : packets) {
        if (p.opcode == Opcode::SMSG_OBJECT_CREATE && read_guid(p) == unit.raw) created = true;
        if (created && p.opcode == Opcode::SMSG_UNIT_HEALTH && read_guid(p) == unit.raw) out.push_back(read_vitals(p));
    }
    return out;
}

Creature& add_npc(test::TestWorld& tw, float x, float y) {
    auto creature = std::make_unique<Creature>(ObjectGuid::make(GuidType::creature, tw.world().next_counter(GuidType::creature)));
    creature->entry = 130;
    creature->level = 30;
    creature->position.x = x;
    creature->position.y = y;
    Creature& added = tw.world().add_creature(std::move(creature));
    tw.world().services().get<IUnitStats>()->init_creature(added, 30, 0, CreatureStatMods{});
    tw.world().events().publish(EntitySpawned{added.guid()});
    return added;
}

void check_vitals(test::TestWorld& tw, test::FakeClient& viewer, const Entity& unit) {
    const IUnitStats& stats = *tw.world().services().get<IUnitStats>();
    const auto got = vitals_after_create(viewer.take_received(), unit.guid());
    TF_CHECK(!got.empty());
    if (got.empty()) return;
    TF_CHECK(got.back().max_health > 1);
    TF_CHECK_EQ(got.back().health, stats.health(unit));
    TF_CHECK_EQ(got.back().max_health, stats.max_health(unit));
    TF_CHECK_EQ(int(got.back().power_type), int(stats.power_type(unit)));
    TF_CHECK_EQ(got.back().power, stats.power(unit));
    TF_CHECK_EQ(got.back().max_power, stats.max_power(unit));
}

}  // namespace

// Its health never changes: nobody sent it again after it appeared.
TF_TEST(s03_vitals_entering_next_to_an_npc) {
    test::TestWorld tw({"s03_stats", "s21_movement"});
    Creature& npc = add_npc(tw, 105.0f, 100.0f);
    tw.advance(std::chrono::seconds(5));
    auto client = tw.connect();
    enter(tw, client, "Aldara", 100.0f, 100.0f);
    tw.tick();
    check_vitals(tw, client, npc);
}

TF_TEST(s03_vitals_walking_up_and_coming_back) {
    test::TestWorld tw({"s03_stats", "s21_movement"});
    Creature& npc = add_npc(tw, 200.0f, 100.0f);
    auto client = tw.connect();
    Player& player = enter(tw, client, "Aldara", 100.0f, 100.0f);
    tw.advance(std::chrono::seconds(5));
    TF_CHECK(vitals_after_create(client.take_received(), npc.guid()).empty());  // too far: nothing about it

    auto walk_to = [&](float x) {
        Position to = player.position;
        to.x = x;
        tw.world().services().get<IVisibility>()->relocate(player, to);
        tw.advance(std::chrono::milliseconds(300));
    };
    walk_to(170.0f);
    check_vitals(tw, client, npc);
    walk_to(100.0f);  // out of sight, and back once it has been hurt
    tw.world().services().get<IUnitStats>()->modify_health(npc, -5);
    tw.tick();
    client.take_received();
    walk_to(170.0f);
    check_vitals(tw, client, npc);
}

TF_TEST(s03_vitals_of_players_and_after_entering_again) {
    test::TestWorld tw({"s03_stats", "s21_movement"});
    auto c1 = tw.connect();
    Player& aldara = enter(tw, c1, "Aldara", 100.0f, 100.0f);
    tw.advance(std::chrono::seconds(5));
    auto c2 = tw.connect();
    Player& bran = enter(tw, c2, "Bran", 105.0f, 100.0f);
    tw.tick();
    check_vitals(tw, c2, aldara);
    check_vitals(tw, c1, bran);

    // The same player enters again (reconnection): it starts from nothing.
    tw.world().events().publish(PlayerLeavingWorld{bran.guid()});
    tw.advance(std::chrono::seconds(5));
    c2.take_received();
    tw.world().events().publish(PlayerEnteredWorld{bran.guid(), false});
    tw.tick();
    const auto packets = c2.take_received();
    TF_CHECK_EQ(vitals_after_create(packets, aldara.guid()).size(), 1u);
    TF_CHECK(!vitals_after_create(packets, bran.guid()).empty());  // its own too
}
