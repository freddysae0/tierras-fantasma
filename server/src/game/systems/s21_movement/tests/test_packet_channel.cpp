// Packets choose their ENet channel (docs/sistemas/21, decision 6): almost
// everything goes reliable; movement goes unreliable. World::flush_network
// passes Packet::channel to EnetServer::send.
#include "common/net/enet_transport.hpp"
#include "common/packet.hpp"
#include "tests/tf_test.hpp"

using namespace tf;

TF_TEST(movement_packet_channel_defaults_to_reliable) {
    const Packet packet{Opcode::SMSG_PONG, {}};
    TF_CHECK_EQ(int(packet.channel), int(kReliableChannel));
}

TF_TEST(movement_packet_channel_constants_match_enet_channels) {
    TF_CHECK_EQ(int(kReliableChannel), int(net::Channel::reliable));
    TF_CHECK_EQ(int(kUnreliableChannel), int(net::Channel::unreliable));
}
