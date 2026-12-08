// CMSG_MOVE_INPUT -> SMSG_MOVE_ACK and the anti-cheat rules
// (docs/sistemas/21-movimiento-y-visibilidad.md, R5-R11).
#include "common/metrics.hpp"
#include "game/core/contracts/s21_movement.hpp"
#include "game/systems/s21_movement/tests/movement_test_helpers.hpp"
#include "tests/tf_test.hpp"

#include <cmath>
#include <memory>

using namespace tf;
using namespace tf::test::s21;

namespace {

bool close_to(float a, float b) { return std::abs(a - b) <= 0.0001f; }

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
