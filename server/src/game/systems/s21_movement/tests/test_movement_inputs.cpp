// CMSG_MOVE_INPUT -> SMSG_MOVE_ACK and the anti-cheat rules
// (docs/sistemas/21-movimiento-y-visibilidad.md, R5-R11).
#include "common/metrics.hpp"
#include "game/core/contracts/s06_spells.hpp"
#include "game/core/contracts/s21_movement.hpp"
#include "game/systems/s21_movement/tests/movement_test_helpers.hpp"
#include "tests/tf_test.hpp"

#include <cmath>
#include <memory>

using namespace tf;
using namespace tf::test::s21;

namespace {

bool close_to(float a, float b) { return std::abs(a - b) <= 0.0001f; }

struct WallTerrain final : ITerrain {
    TerrainInfo at(std::uint32_t map, float x, float y) const override {
        TerrainInfo info;
        info.walkable = is_walkable(map, x, y);
        return info;
    }
    bool is_walkable(std::uint32_t, float x, float) const override { return x < 12.0f; }
    std::uint64_t seed(std::uint32_t) const override { return 1; }
};

}  // namespace

TF_TEST(movement_input_east_is_acked_with_the_server_position) {
    test::TestWorld tw({"s21_movement"});
    auto client = tw.connect();
    Player& player = enter(tw, client, "Aldara", 10.5f, 10.5f);
    client.take_received();

    send_input(client, 1, 3);  // east
    tw.tick();
    auto ack = client.expect(Opcode::SMSG_MOVE_ACK);
    TF_CHECK(ack.has_value());
    if (!ack) return;
    const auto a = read_ack(*ack);
    TF_CHECK_EQ(a.sequence, 1u);
    TF_CHECK(close_to(a.x, 10.7f));
    TF_CHECK(close_to(a.y, 10.5f));
    TF_CHECK(close_to(a.speed, 4.0f));
    TF_CHECK_EQ(int(ack->channel), int(kUnreliableChannel));
    TF_CHECK(close_to(player.position.x, 10.7f));
    TF_CHECK(player.position.facing == Facing::east);
}

TF_TEST(movement_applies_one_input_per_tick_in_order) {
    test::TestWorld tw({"s21_movement"});
    auto client = tw.connect();
    Player& player = enter(tw, client, "Aldara", 10.5f, 10.5f);
    client.take_received();

    send_input(client, 1, 3);
    send_input(client, 2, 3);
    send_input(client, 3, 5);  // south
    for (std::uint32_t expected = 1; expected <= 3; ++expected) {
        tw.tick();
        auto acks = only(client.take_received(), Opcode::SMSG_MOVE_ACK);
        TF_CHECK_EQ(acks.size(), 1u);
        if (!acks.empty()) TF_CHECK_EQ(read_ack(acks[0]).sequence, expected);
    }
    TF_CHECK(close_to(player.position.x, 10.9f));
    TF_CHECK(close_to(player.position.y, 10.7f));
}

TF_TEST(movement_sequences_can_only_go_forward) {
    test::TestWorld tw({"s21_movement"});
    auto client = tw.connect();
    enter(tw, client, "Aldara", 10.5f, 10.5f);
    client.take_received();
    const auto before = metrics().counter("movement.inputs_out_of_order");

    send_input(client, 5, 3);
    send_input(client, 5, 3);  // repeated
    send_input(client, 3, 3);  // older
    tw.advance(std::chrono::milliseconds(150));
    TF_CHECK_EQ(client.count(Opcode::SMSG_MOVE_ACK), 1u);
    TF_CHECK_EQ(metrics().counter("movement.inputs_out_of_order") - before, 2u);
}

TF_TEST(movement_rejects_invalid_directions_and_truncated_inputs) {
    test::TestWorld tw({"s21_movement"});
    auto client = tw.connect();
    Player& player = enter(tw, client, "Aldara", 10.5f, 10.5f);
    client.take_received();
    const auto before = metrics().counter("movement.inputs_rejected");

    send_input(client, 1, 9);
    client.send(Opcode::CMSG_MOVE_INPUT, [](ByteBuffer& b) { b.write_u32(2); });  // no direction
    tw.tick();
    TF_CHECK_EQ(client.count(Opcode::SMSG_MOVE_ACK), 0u);
    TF_CHECK_EQ(metrics().counter("movement.inputs_rejected") - before, 2u);
    TF_CHECK(close_to(player.position.x, 10.5f));
}

TF_TEST(movement_caps_the_inputs_accepted_per_second) {
    test::TestWorld tw({"s21_movement"}, "Movement.MaxInputsPerSecond = 5\n");
    auto client = tw.connect();
    Player& player = enter(tw, client, "Aldara", 10.5f, 10.5f);
    client.take_received();
    const auto before = metrics().counter("movement.inputs_rate_limited");

    for (std::uint32_t seq = 1; seq <= 10; ++seq) send_input(client, seq, 3);
    tw.advance(std::chrono::milliseconds(500));
    TF_CHECK_EQ(client.count(Opcode::SMSG_MOVE_ACK), 5u);
    TF_CHECK_EQ(metrics().counter("movement.inputs_rate_limited") - before, 5u);
    TF_CHECK(close_to(player.position.x, 10.5f + 5 * 0.2f));  // a speed hack gains nothing
}

TF_TEST(movement_accepts_a_short_burst_after_a_slow_tick) {
    test::TestWorld tw({"s21_movement"});
    auto client = tw.connect();
    enter(tw, client, "Aldara", 10.5f, 10.5f);
    client.take_received();
    const auto before = metrics().counter("movement.inputs_rate_limited");
    for (std::uint32_t seq = 1; seq <= 6; ++seq) send_input(client, seq, 3);  // two client frames at once
    tw.advance(std::chrono::milliseconds(400));
    TF_CHECK_EQ(metrics().counter("movement.inputs_rate_limited") - before, 0u);
    TF_CHECK_EQ(client.count(Opcode::SMSG_MOVE_ACK), 6u);
}

TF_TEST(movement_queue_drops_the_oldest_when_full) {
    test::TestWorld tw({"s21_movement"}, "Movement.MaxInputsPerSecond = 20\nMovement.MaxQueuedInputs = 3\n");
    auto client = tw.connect();
    enter(tw, client, "Aldara", 10.5f, 10.5f);
    client.take_received();

    for (std::uint32_t seq = 1; seq <= 5; ++seq) send_input(client, seq, 3);
    tw.advance(std::chrono::milliseconds(250));
    auto acks = only(client.take_received(), Opcode::SMSG_MOVE_ACK);
    TF_CHECK_EQ(acks.size(), 3u);
    if (!acks.empty()) TF_CHECK_EQ(read_ack(acks[0]).sequence, 3u);  // 1 and 2 were dropped
}

TF_TEST(movement_without_inputs_never_repeats_the_last_direction) {
    test::TestWorld tw({"s21_movement"});
    auto client = tw.connect();
    Player& player = enter(tw, client, "Aldara", 10.5f, 10.5f);

    send_input(client, 1, 3);
    tw.tick();
    tw.advance(std::chrono::milliseconds(500));  // the stop never arrives
    TF_CHECK(close_to(player.position.x, 10.7f));
}

TF_TEST(movement_collides_with_the_terrain) {
    test::TestWorld tw({"s21_movement"});
    tw.world().services().provide<ITerrain>(std::make_shared<AsciiTerrain>(std::vector<std::string>{
        "##########", "#........#", "#........#", "#...##...#", "#........#", "##########"}));
    auto client = tw.connect();
    Player& player = enter(tw, client, "Aldara", 2.5f, 1.2f);

    send_input(client, 1, 1);  // north: wall
    send_input(client, 2, 2);  // north-east: slides along it
    tw.advance(std::chrono::milliseconds(100));
    TF_CHECK(close_to(player.position.x, 2.641421356f));
    TF_CHECK(close_to(player.position.y, 1.2f));
}

TF_TEST(movement_speed_comes_from_the_server) {
    test::TestWorld tw({"s21_movement"});
    auto client = tw.connect();
    Player& player = enter(tw, client, "Aldara", 10.5f, 10.5f);
    client.take_received();

    auto* movement = tw.world().services().get<IMovement>();
    TF_CHECK(movement != nullptr);
    if (!movement) return;
    TF_CHECK(close_to(movement->speed(player), 4.0f));
    movement->set_speed(player, 8.0f);
    send_input(client, 1, 3);
    tw.tick();
    auto ack = client.expect(Opcode::SMSG_MOVE_ACK);
    TF_CHECK(ack.has_value());
    if (ack) {
        TF_CHECK(close_to(read_ack(*ack).speed, 8.0f));
        TF_CHECK(close_to(read_ack(*ack).x, 10.9f));
    }
    TF_CHECK(movement->is_moving(player));
}

// The auras of 06 on a player: slows, roots and stuns (control_flags' contract).
TF_TEST(movement_auras_slow_and_hold_the_player) {
    struct Auras final : ISpells {
        std::int32_t speed_pct = 0;
        std::uint32_t control = 0;
        bool cast(Entity&, std::uint32_t, ObjectGuid) override { return false; }
        bool apply_aura(Entity&, std::uint32_t, ObjectGuid, std::uint32_t) override { return false; }
        void remove_aura(Entity&, std::uint32_t) override {}
        bool has_aura(const Entity&, std::uint32_t) const override { return false; }
        bool knows_spell(const Player&, std::uint32_t) const override { return false; }
        void learn_spell(Player&, std::uint32_t) override {}
        std::int32_t aura_stat_modifier(const Entity&, std::uint8_t) const override { return 0; }
        std::int32_t aura_modifier(const Entity&, AuraModifier kind) const override { return kind == AuraModifier::speed_pct ? speed_pct : 0; }
        std::uint32_t control_flags(const Entity&) const override { return control; }
    };
    test::TestWorld tw({"s21_movement"});
    auto auras = std::make_shared<Auras>();
    tw.world().services().provide<ISpells>(auras);
    auto client = tw.connect();
    Player& player = enter(tw, client, "Aldara", 10.5f, 10.5f);
    client.take_received();
    std::uint32_t sequence = 0;
    auto step_east = [&] {
        const float before = player.position.x;
        send_input(client, ++sequence, 3);
        tw.tick();
        auto ack = client.expect(Opcode::SMSG_MOVE_ACK);
        TF_CHECK(ack.has_value());
        if (ack) TF_CHECK(close_to(read_ack(*ack).x, player.position.x));
        return player.position.x - before;
    };
    TF_CHECK(close_to(step_east(), 0.2f));
    auras->speed_pct = -50;
    TF_CHECK(close_to(step_east(), 0.1f));
    auras->speed_pct = -300;  // slows never stop or turn a unit around
    TF_CHECK(close_to(step_east(), 0.02f));
    auras->speed_pct = 0;
    for (auto held : {ISpells::control_rooted, ISpells::control_stunned, ISpells::control_asleep, ISpells::control_incapacitated, ISpells::control_feared}) {
        auras->control = held;
        TF_CHECK(close_to(step_east(), 0.0f));
    }
    auras->control = ISpells::control_silenced;
    TF_CHECK(close_to(step_east(), 0.2f));
}

// IMovement::carry (08: the floor drags it, a blow throws it): it is not a
// teleport, so the inputs on their way still count.
TF_TEST(movement_carry_adds_to_the_inputs_and_slides_on_walls) {
    test::TestWorld tw({"s21_movement"});
    auto terrain = std::make_shared<WallTerrain>();
    tw.world().services().provide<ITerrain>(terrain);
    auto client = tw.connect();
    Player& player = enter(tw, client, "Aldara", 10.5f, 10.5f);
    client.take_received();
    auto* movement = tw.world().services().get<IMovement>();

    send_input(client, 1, 3);  // east: +0.2
    movement->carry(player, -0.1f, 0.3f);
    tw.tick();
    TF_CHECK(close_to(player.position.x, 10.6f));
    TF_CHECK(close_to(player.position.y, 10.8f));
    auto acks = only(client.take_received(), Opcode::SMSG_MOVE_ACK);
    TF_CHECK_EQ(acks.size(), 1u);  // the one of the input already says where it is
    if (!acks.empty()) TF_CHECK(close_to(read_ack(acks[0]).y, 10.8f));

    // Standing still: its client is told every tick, and once more, reliably, at the end.
    movement->carry(player, 0.1f, 0.0f);
    tw.tick();
    tw.tick();
    tw.tick();
    acks = only(client.take_received(), Opcode::SMSG_MOVE_ACK);
    TF_CHECK_EQ(acks.size(), 2u);
    if (acks.size() == 2) {
        TF_CHECK_EQ(read_ack(acks[1]).sequence, 1u);
        TF_CHECK(close_to(read_ack(acks[1]).x, 10.7f));
        TF_CHECK_EQ(int(acks[0].channel), int(kUnreliableChannel));
        TF_CHECK_EQ(int(acks[1].channel), int(kReliableChannel));
    }

    for (int i = 0; i < 20; ++i) movement->carry(player, 0.2f, 0.1f);  // the wall is at x = 12
    TF_CHECK(player.position.x > 11.0f && player.position.x < 12.0f);
    TF_CHECK(close_to(player.position.y, 12.8f));
}
