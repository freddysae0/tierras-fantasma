// Who sees what: creation, destruction and movement blocks
// (docs/sistemas/21-movimiento-y-visibilidad.md, R12-R23).
#include "common/metrics.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s21_movement.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/systems/s21_movement/tests/movement_test_helpers.hpp"
#include "tests/tf_test.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <random>
#include <set>

using namespace tf;
using namespace tf::test::s21;

namespace {

constexpr auto kBatch = std::chrono::milliseconds(250);

bool close_to(float a, float b) { return std::abs(a - b) <= 0.0001f; }

std::set<std::uint64_t> created(test::FakeClient& client) {
    std::set<std::uint64_t> out;
    for (const auto& p : only(client.take_received(), Opcode::SMSG_OBJECT_CREATE)) out.insert(read_create(p).guid);
    return out;
}

class FakeCreatures final : public ICreatures {
public:
    const CreatureInfo* info(std::uint32_t entry) const override {
        for (const auto& i : infos) {
            if (i.entry == entry) return &i;
        }
        return nullptr;
    }
    Creature* spawn(std::uint32_t, const Position&) override { return nullptr; }
    void despawn(ObjectGuid) override {}
    bool has_npc_flag(const Creature&, NpcFlag) const override { return false; }
    std::vector<CreatureInfo> infos;
};

Creature& add_creature(test::TestWorld& tw, std::uint32_t entry, float x, float y) {
    auto creature = std::make_unique<Creature>(ObjectGuid::make(GuidType::creature, tw.world().next_counter(GuidType::creature)));
    creature->entry = entry;
    creature->level = 3;
    creature->position.x = x;
    creature->position.y = y;
    return tw.world().add_creature(std::move(creature));
}

IVisibility& visibility(test::TestWorld& tw) { return *tw.world().services().get<IVisibility>(); }

}  // namespace

TF_TEST(visibility_enter_world_sends_own_create_first_then_neighbours) {
    test::TestWorld tw({"s21_movement"});
    auto a = tw.connect();
    auto b = tw.connect();
    Player& pa = enter(tw, a, "Aldara", 100.0f, 100.0f);
    pa.get_or_add<Appearance>().hair_style = 7;

    auto first = a.take_received();
    TF_CHECK(!first.empty());
    if (first.empty()) return;
    TF_CHECK(first[0].opcode == Opcode::SMSG_OBJECT_CREATE);  // its own block, first
    const auto self = read_create(first[0]);
    TF_CHECK_EQ(self.guid, pa.guid().raw);
    TF_CHECK_EQ(int(self.type), int(ObjectType::OBJECT_PLAYER));
    TF_CHECK_EQ(self.name, std::string("Aldara"));
    TF_CHECK(close_to(self.x, 100.0f) && close_to(self.speed, 4.0f));

    Player& pb = enter(tw, b, "Bran", 110.0f, 100.0f);
    auto to_b = only(b.take_received(), Opcode::SMSG_OBJECT_CREATE);
    TF_CHECK_EQ(to_b.size(), 2u);
    if (to_b.size() == 2) {
        TF_CHECK_EQ(read_create(to_b[0]).guid, pb.guid().raw);
        const auto seen = read_create(to_b[1]);
        TF_CHECK_EQ(seen.guid, pa.guid().raw);
        TF_CHECK_EQ(int(seen.hair_style), 7);  // appearance from the Appearance component
        TF_CHECK_EQ(int(seen.faction), int(Faction::seal));
    }
    TF_CHECK(created(a) == std::set<std::uint64_t>{pb.guid().raw});
    TF_CHECK(visibility(tw).can_see(pa, pb.guid()));
}

TF_TEST(visibility_radius_enters_at_40_and_leaves_beyond_42) {
    test::TestWorld tw({"s21_movement"});
    auto a = tw.connect();
    auto b = tw.connect();
    Player& pa = enter(tw, a, "Aldara", 100.0f, 100.0f);
    Player& pb = enter(tw, b, "Bran", 141.0f, 100.0f);
    TF_CHECK(!visibility(tw).can_see(pa, pb.guid()));
    a.take_received();

    auto move_b = [&](float x) {
        Position to = pb.position;
        to.x = x;
        visibility(tw).relocate(pb, to);
        tw.advance(kBatch);
    };
    move_b(140.0f);
    TF_CHECK(visibility(tw).can_see(pa, pb.guid()));
    TF_CHECK_EQ(a.count(Opcode::SMSG_OBJECT_CREATE), 1u);
    move_b(141.5f);  // inside the leave margin: still known
    TF_CHECK(visibility(tw).can_see(pa, pb.guid()));
    TF_CHECK_EQ(a.count(Opcode::SMSG_OBJECT_DESTROY), 0u);
    move_b(143.0f);
    TF_CHECK(!visibility(tw).can_see(pa, pb.guid()));
    auto destroy = a.expect(Opcode::SMSG_OBJECT_DESTROY);
    TF_CHECK(destroy && read_guid(*destroy) == pb.guid().raw);
}

TF_TEST(visibility_other_maps_are_never_seen) {
    test::TestWorld tw({"s21_movement"});
    auto a = tw.connect();
    auto b = tw.connect();
    Player& pa = enter(tw, a, "Aldara", 100.0f, 100.0f, 0);
    Player& pb = enter(tw, b, "Bran", 100.0f, 100.0f, 1);
    tw.advance(kBatch);
    TF_CHECK(!visibility(tw).can_see(pa, pb.guid()));
    TF_CHECK(created(a) == std::set<std::uint64_t>{pa.guid().raw});
    TF_CHECK(visibility(tw).players_near(pa.position, 10.0f).size() == 1u);
}

TF_TEST(visibility_move_update_goes_to_watchers_once_per_tick_unreliable) {
    test::TestWorld tw({"s21_movement"});
    auto a = tw.connect();
    auto b = tw.connect();
    enter(tw, a, "Aldara", 100.0f, 100.0f);
    Player& pb = enter(tw, b, "Bran", 105.0f, 100.0f);
    a.take_received();
    b.take_received();

    send_input(b, 1, 3);
    tw.tick();
    auto updates = only(a.take_received(), Opcode::SMSG_MOVE_UPDATE);
    TF_CHECK_EQ(updates.size(), 1u);
    if (!updates.empty()) {
        const auto u = read_update(updates[0]);
        TF_CHECK_EQ(u.guid, pb.guid().raw);
        TF_CHECK(close_to(u.x, 105.2f));
        TF_CHECK_EQ(int(u.moving), 1);
        TF_CHECK_EQ(int(u.facing), 2);  // right
        TF_CHECK_EQ(int(updates[0].channel), int(kUnreliableChannel));
    }
    TF_CHECK_EQ(b.count(Opcode::SMSG_MOVE_UPDATE), 0u);  // the mover gets its ACK instead

    send_input(b, 2, 0);  // stop
    tw.tick();
    updates = only(a.take_received(), Opcode::SMSG_MOVE_UPDATE);
    TF_CHECK_EQ(updates.size(), 1u);
    if (!updates.empty()) TF_CHECK_EQ(int(read_update(updates[0]).moving), 0);

    tw.tick();  // nothing changes: nothing is sent
    TF_CHECK_EQ(a.count(Opcode::SMSG_MOVE_UPDATE), 0u);
}

TF_TEST(visibility_player_without_inputs_stops_for_the_watchers) {
    test::TestWorld tw({"s21_movement"});
    auto a = tw.connect();
    auto b = tw.connect();
    enter(tw, a, "Aldara", 100.0f, 100.0f);
    Player& pb = enter(tw, b, "Bran", 105.0f, 100.0f);
    send_input(b, 1, 3);
    tw.tick();
    a.take_received();

    tw.advance(std::chrono::milliseconds(300));  // the stop was lost
    auto updates = only(a.take_received(), Opcode::SMSG_MOVE_UPDATE);
    TF_CHECK_EQ(updates.size(), 1u);
    if (!updates.empty()) TF_CHECK_EQ(int(read_update(updates[0]).moving), 0);
    TF_CHECK(!tw.world().services().get<IMovement>()->is_moving(pb));
}

TF_TEST(visibility_leaving_world_destroys_for_the_watchers) {
    test::TestWorld tw({"s21_movement"});
    auto a = tw.connect();
    auto b = tw.connect();
    enter(tw, a, "Aldara", 100.0f, 100.0f);
    Player& pb = enter(tw, b, "Bran", 105.0f, 100.0f);
    a.take_received();

    tw.world().events().publish(PlayerLeavingWorld{pb.guid()});
    auto destroy = a.expect(Opcode::SMSG_OBJECT_DESTROY);
    TF_CHECK(destroy && read_guid(*destroy) == pb.guid().raw);
}

TF_TEST(visibility_creates_creatures_with_their_template) {
    test::TestWorld tw({"s21_movement"});
    auto creatures = std::make_shared<FakeCreatures>();
    CreatureInfo boar;
    boar.entry = 10;
    boar.name = "Jabalí";
    CreatureInfo vendor;
    vendor.entry = 20;
    vendor.name = "Vendedora";
    vendor.npc_flags = static_cast<std::uint32_t>(NpcFlag::vendor);
    creatures->infos = {boar, vendor};
    tw.world().services().provide<ICreatures>(creatures);

    auto a = tw.connect();
    enter(tw, a, "Aldara", 100.0f, 100.0f);
    a.take_received();

    Creature& c1 = add_creature(tw, 10, 110.0f, 100.0f);
    tw.world().events().publish(EntitySpawned{c1.guid()});
    Creature& c2 = add_creature(tw, 20, 90.0f, 100.0f);
    tw.world().events().publish(EntitySpawned{c2.guid()});

    auto creates = only(a.take_received(), Opcode::SMSG_OBJECT_CREATE);
    TF_CHECK_EQ(creates.size(), 2u);
    if (creates.size() == 2) {
        const auto first = read_create(creates[0]);
        TF_CHECK_EQ(first.guid, c1.guid().raw);
        TF_CHECK_EQ(int(first.type), int(ObjectType::OBJECT_CREATURE));
        TF_CHECK_EQ(first.template_id, 10u);
        TF_CHECK_EQ(first.name, std::string("Jabalí"));
        TF_CHECK_EQ(int(first.level), 3);
        TF_CHECK(close_to(first.speed, 2.0f));
        TF_CHECK_EQ(int(read_create(creates[1]).type), int(ObjectType::OBJECT_NPC));
    }

    tw.world().events().publish(EntityDespawned{c1.guid()});
    auto destroy = a.expect(Opcode::SMSG_OBJECT_DESTROY);
    TF_CHECK(destroy && read_guid(*destroy) == c1.guid().raw);
}

TF_TEST(visibility_relocate_moves_creatures_and_publishes_entity_moved) {
    test::TestWorld tw({"s21_movement"});
    int moved = 0;
    tw.world().events().subscribe<EntityMoved>([&](const EntityMoved& e) {
        if (e.entity.type() == GuidType::creature) ++moved;
    });
    auto a = tw.connect();
    enter(tw, a, "Aldara", 100.0f, 100.0f);
    Creature& boar = add_creature(tw, 10, 110.0f, 100.0f);
    tw.world().events().publish(EntitySpawned{boar.guid()});
    a.take_received();

    Position to = boar.position;
    to.x = 110.1f;
    to.facing = Facing::east;
    visibility(tw).relocate(boar, to);
    TF_CHECK_EQ(moved, 1);
    tw.tick();
    auto updates = only(a.take_received(), Opcode::SMSG_MOVE_UPDATE);
    TF_CHECK_EQ(updates.size(), 1u);
    if (!updates.empty()) {
        TF_CHECK(close_to(read_update(updates[0]).x, 110.1f));
        TF_CHECK_EQ(int(read_update(updates[0]).moving), 1);
    }
    tw.tick();  // not moved again: it has stopped
    updates = only(a.take_received(), Opcode::SMSG_MOVE_UPDATE);
    TF_CHECK_EQ(updates.size(), 1u);
    if (!updates.empty()) TF_CHECK_EQ(int(read_update(updates[0]).moving), 0);
}

TF_TEST(visibility_teleport_updates_at_once_and_acks_reliably) {
    test::TestWorld tw({"s21_movement"});
    auto a = tw.connect();
    auto b = tw.connect();
    auto c = tw.connect();
    Player& pa = enter(tw, a, "Aldara", 100.0f, 100.0f);
    Player& pb = enter(tw, b, "Bran", 105.0f, 100.0f);
    Player& pc = enter(tw, c, "Cora", 1000.0f, 1000.0f);
    send_input(a, 7, 3);
    send_input(a, 8, 3);
    tw.tick();  // applies 7; 8 stays queued
    a.take_received();
    b.take_received();
    c.take_received();

    Position far = pa.position;
    far.x = 1001.0f;
    far.y = 1000.0f;
    visibility(tw).relocate(pa, far);  // no tick needed

    auto to_a = a.take_received();
    auto acks = only(to_a, Opcode::SMSG_MOVE_ACK);
    TF_CHECK_EQ(acks.size(), 1u);
    if (!acks.empty()) {
        TF_CHECK_EQ(read_ack(acks[0]).sequence, 8u);  // the dropped input is acknowledged too
        TF_CHECK(close_to(read_ack(acks[0]).x, 1001.0f));
        TF_CHECK_EQ(int(acks[0].channel), int(kReliableChannel));
    }
    auto destroys = only(to_a, Opcode::SMSG_OBJECT_DESTROY);
    TF_CHECK(destroys.size() == 1u && read_guid(destroys[0]) == pb.guid().raw);
    auto creates = only(to_a, Opcode::SMSG_OBJECT_CREATE);
    TF_CHECK(creates.size() == 1u && read_create(creates[0]).guid == pc.guid().raw);
    TF_CHECK_EQ(b.count(Opcode::SMSG_OBJECT_DESTROY), 1u);
    TF_CHECK_EQ(c.count(Opcode::SMSG_OBJECT_CREATE), 1u);

    tw.tick();  // the queued input was for the old place: not applied
    TF_CHECK(close_to(pa.position.x, 1001.0f));
}

TF_TEST(visibility_grid_queries_match_a_full_search) {
    test::TestWorld tw({"s21_movement"});
    std::mt19937 rng(1347);
    std::uniform_real_distribution<float> coord(-80.0f, 80.0f);
    for (int i = 0; i < 200; ++i) {
        Creature& creature = add_creature(tw, 1, coord(rng), coord(rng));
        tw.world().events().publish(EntitySpawned{creature.guid()});
    }
    for (int i = 0; i < 20; ++i) {
        Position centre;
        centre.x = coord(rng);
        centre.y = coord(rng);
        const float radius = 5.0f + static_cast<float>(i) * 2.0f;
        std::set<std::uint64_t> expected;
        tw.world().for_each_creature([&](Creature& c) {
            if (std::hypot(c.position.x - centre.x, c.position.y - centre.y) <= radius) expected.insert(c.guid().raw);
        });
        std::set<std::uint64_t> got;
        for (Entity* e : visibility(tw).entities_near(centre, radius)) got.insert(e->guid().raw);
        TF_CHECK(got == expected);
    }
}

TF_TEST(visibility_send_to_nearby_reaches_who_knows_the_source) {
    test::TestWorld tw({"s21_movement"});
    auto a = tw.connect();
    auto b = tw.connect();
    auto far = tw.connect();
    Player& pa = enter(tw, a, "Aldara", 100.0f, 100.0f);
    enter(tw, b, "Bran", 120.0f, 100.0f);
    enter(tw, far, "Lejos", 300.0f, 100.0f);
    a.take_received();
    b.take_received();
    far.take_received();

    const Packet pong{Opcode::SMSG_PONG, {}};
    visibility(tw).send_to_nearby(pa, pong, false);
    TF_CHECK_EQ(a.count(Opcode::SMSG_PONG), 0u);
    TF_CHECK_EQ(b.count(Opcode::SMSG_PONG), 1u);
    TF_CHECK_EQ(far.count(Opcode::SMSG_PONG), 0u);
    visibility(tw).send_to_nearby(pa, pong, true);
    TF_CHECK_EQ(a.count(Opcode::SMSG_PONG), 1u);
}

TF_TEST(visibility_batch_destroys_entities_removed_without_event) {
    test::TestWorld tw({"s21_movement"});
    auto a = tw.connect();
    enter(tw, a, "Aldara", 100.0f, 100.0f);
    Creature& boar = add_creature(tw, 10, 110.0f, 100.0f);
    const auto guid = boar.guid();
    tw.world().events().publish(EntitySpawned{guid});
    a.take_received();

    tw.world().remove_creature(guid);  // a system forgot EntityDespawned
    tw.advance(kBatch);
    auto destroy = a.expect(Opcode::SMSG_OBJECT_DESTROY);
    TF_CHECK(destroy && read_guid(*destroy) == guid.raw);
}

TF_TEST(visibility_batch_tracks_entities_spawned_without_event) {
    test::TestWorld tw({"s21_movement"});
    auto a = tw.connect();
    test::PlayerSpec spec;
    spec.position.x = 100.0f;
    spec.position.y = 100.0f;
    Player& pa = tw.spawn_player(a, spec);  // no PlayerEnteredWorld
    Creature& boar = add_creature(tw, 10, 110.0f, 100.0f);  // no EntitySpawned
    tw.advance(kBatch);
    TF_CHECK(created(a) == (std::set<std::uint64_t>{pa.guid().raw, boar.guid().raw}));
}

TF_TEST(visibility_counts_creates_destroys_and_batches) {
    test::TestWorld tw({"s21_movement"});
    const auto creates = metrics().counter("visibility.creates");
    const auto batches = metrics().counter("visibility.batches");
    auto a = tw.connect();
    enter(tw, a, "Aldara", 100.0f, 100.0f);
    tw.advance(kBatch);
    TF_CHECK_EQ(metrics().counter("visibility.creates") - creates, 1u);
    TF_CHECK_EQ(metrics().counter("visibility.batches") - batches, 1u);
}

// Nobody walks: nothing to look at, however many there are.
TF_TEST(visibility_still_entities_cost_nothing) {
    test::TestWorld tw({"s21_movement"});
    std::vector<Creature*> boars;
    for (std::uint32_t i = 0; i < 300; ++i) {
        boars.push_back(&add_creature(tw, 10 + i, 100.0f + 3.0f * static_cast<float>(i), 100.0f));
        tw.world().events().publish(EntitySpawned{boars.back()->guid()});
    }
    tw.advance(std::chrono::milliseconds(300));
    const auto before = metrics().counter("movement.entities_checked");
    tw.advance(std::chrono::seconds(1));
    TF_CHECK_EQ(metrics().counter("movement.entities_checked") - before, 0u);
    tw.world().services().get<IVisibility>()->relocate(*boars[3], {0, 109.5f, 100.0f, Facing::east});
    tw.advance(std::chrono::seconds(1));
    TF_CHECK_EQ(metrics().counter("movement.entities_checked") - before, 2u);  // the step, and that it has stopped
}

// R16 without peaks: a crowd that came in together does not look around on the same tick.
TF_TEST(visibility_players_take_turns_to_look_around) {
    test::TestWorld tw({"s21_movement"});
    std::vector<test::FakeClient> clients;
    for (std::uint32_t i = 0; i < 50; ++i) {
        clients.push_back(tw.connect());
        test::PlayerSpec spec;
        spec.name = "Jugador" + std::string(1, static_cast<char>('a' + i / 26)) + static_cast<char>('a' + i % 26);
        spec.position.x = 100.0f + static_cast<float>(i);
        spec.position.y = 100.0f;
        spec.account_id = i + 1;
        Player& player = tw.spawn_player(clients.back(), spec);
        tw.world().events().publish(PlayerEnteredWorld{player.guid(), false});
    }
    std::uint64_t most = 0, all = 0;
    for (int i = 0; i < 5; ++i) {  // one interval
        const auto before = metrics().counter("visibility.player_updates");
        tw.tick();
        const auto now = metrics().counter("visibility.player_updates") - before;
        most = std::max(most, now);
        all += now;
    }
    TF_CHECK_EQ(all, 50u);
    TF_CHECK(most <= 15u);
}
