#include "tf_test.hpp"

#include "common/metrics.hpp"
#include "common/session.hpp"

#include <cstddef>
#include <cstdint>

using tf::Opcode;
using tf::Packet;
using tf::Session;
using tf::SessionState;

namespace {

tf::OpcodeTable make_table(int& login_calls) {
    tf::OpcodeTable table;
    table.add(Opcode::CMSG_PING, SessionState::unauthenticated, tf::handle_ping);
    table.add(Opcode::CMSG_PLAYER_LOGIN, SessionState::authenticated,
              [&login_calls](Session&, Packet&) { ++login_calls; });
    return table;
}

Packet packet(Opcode op) { return Packet{op, {}}; }

}  // namespace

TF_TEST(session_ping_is_accepted_in_any_state_and_answers_pong) {
    int login_calls = 0;
    const auto table = make_table(login_calls);
    Session session(1);
    tf::ByteBuffer payload;
    payload.write_u32(1234);
    session.queue(Packet{Opcode::CMSG_PING, payload});

    const auto result = session.update(table, 100);
    TF_CHECK_EQ(result.processed, std::size_t(1));
    TF_CHECK_EQ(session.outbox().size(), std::size_t(1));
    TF_CHECK(session.outbox()[0].opcode == Opcode::SMSG_PONG);
    tf::ByteBuffer reply(session.outbox()[0].payload.data());
    TF_CHECK_EQ(reply.read_u32().value_or(0), std::uint32_t(1234));
}

TF_TEST(session_drops_opcodes_received_in_the_wrong_state) {
    int login_calls = 0;
    const auto table = make_table(login_calls);
    Session session(2);  // starts unauthenticated
    session.queue(packet(Opcode::CMSG_PLAYER_LOGIN));

    const auto result = session.update(table, 100);
    TF_CHECK_EQ(login_calls, 0);
    TF_CHECK_EQ(result.dropped_wrong_state, std::size_t(1));
    TF_CHECK_EQ(result.processed, std::size_t(0));
}

TF_TEST(session_accepts_opcode_once_state_is_reached) {
    int login_calls = 0;
    const auto table = make_table(login_calls);
    Session session(3);
    session.set_state(SessionState::authenticated);
    session.queue(packet(Opcode::CMSG_PLAYER_LOGIN));
    session.update(table, 100);
    TF_CHECK_EQ(login_calls, 1);
}

TF_TEST(session_states_are_ordered_in_world_includes_authenticated) {
    int login_calls = 0;
    const auto table = make_table(login_calls);
    Session session(4);
    session.set_state(SessionState::in_world);
    session.queue(packet(Opcode::CMSG_PLAYER_LOGIN));
    session.update(table, 100);
    TF_CHECK_EQ(login_calls, 1);
}

TF_TEST(session_drops_unknown_opcodes) {
    int login_calls = 0;
    const auto table = make_table(login_calls);
    Session session(5);
    session.queue(packet(static_cast<Opcode>(0x7777)));
    const auto result = session.update(table, 100);
    TF_CHECK_EQ(result.dropped_unknown, std::size_t(1));
}

TF_TEST(session_processes_at_most_n_packets_per_update) {
    int login_calls = 0;
    const auto table = make_table(login_calls);
    Session session(6);
    for (int i = 0; i < 5; ++i) session.queue(packet(Opcode::CMSG_PING));

    auto result = session.update(table, 3);
    TF_CHECK_EQ(result.processed, std::size_t(3));
    TF_CHECK_EQ(session.pending(), std::size_t(2));
    result = session.update(table, 3);
    TF_CHECK_EQ(result.processed, std::size_t(2));
    TF_CHECK_EQ(session.pending(), std::size_t(0));
}

TF_TEST(session_dropped_packets_are_counted_in_metrics) {
    int login_calls = 0;
    const auto table = make_table(login_calls);
    tf::metrics().reset();
    Session session(7);
    session.queue(packet(Opcode::CMSG_PLAYER_LOGIN));
    session.queue(packet(static_cast<Opcode>(0x7777)));
    session.update(table, 100);
    TF_CHECK_EQ(tf::metrics().counter("session.packets_dropped"), std::uint64_t(2));
}
