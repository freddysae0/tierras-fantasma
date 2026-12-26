// ENet transport (docs/sistemas/23-protocolo-de-red.md).
//
// One protocol packet per ENet packet: header (opcode u16 + size u16) followed
// by the payload. Two channels:
//   channel 0 = reliable and ordered (almost everything)
//   channel 1 = unreliable and sequenced (movement: a newer one replaces an older one)
//
// Encryption (spec 23 R27-R31): when a connection has a PacketCipher, every
// ENet packet is sealed on send and opened on receive; the frame inside is the
// same. Metrics (R25): packets and bytes per opcode, both directions.
//
// Everything is non-blocking: poll() is called once per tick from the world
// thread, so the network never runs on its own thread and never races the world.
#pragma once

#include "common/net/packet_cipher.hpp"
#include "common/packet.hpp"

#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

struct _ENetHost;
struct _ENetPeer;

namespace tf::net {

enum class Channel : std::uint8_t { reliable = 0, unreliable = 1 };
constexpr std::size_t kChannelCount = 2;

using ConnectionId = std::uint64_t;

// Frames a packet for the wire (header + payload).
std::vector<std::uint8_t> frame(const Packet& packet);
// Parses one wire frame. Rejects frames whose header size does not match.
std::optional<Packet> unframe(const std::uint8_t* data, std::size_t size);

struct ServerEvents {
    std::function<void(ConnectionId, const std::string& address)> on_connect;
    std::function<void(ConnectionId, Packet)> on_packet;
    std::function<void(ConnectionId)> on_disconnect;
    // Called for frames that do not parse or do not decrypt. If set, the
    // handler decides how to close (to send SMSG_SESSION_CLOSED first); if not,
    // the connection is closed at once.
    std::function<void(ConnectionId)> on_malformed;
    // Cipher of a connection, or nullptr for plain packets.
    std::function<PacketCipher*(ConnectionId)> cipher_for;
};

// Counts net.rx|tx.packets|bytes.<OPCODE> (bytes = what went on the wire).
void count_packet(const char* direction, Opcode opcode, std::size_t wire_bytes);

class EnetServer {
public:
    EnetServer();
    ~EnetServer();
    EnetServer(const EnetServer&) = delete;
    EnetServer& operator=(const EnetServer&) = delete;

    // bind_address "0.0.0.0" or "127.0.0.1"; port 0 picks a free port.
    bool start(const std::string& bind_address, std::uint16_t port, std::size_t max_connections);
    std::uint16_t port() const;

    // Handles every pending network event without blocking.
    void poll(const ServerEvents& events);

    bool send(ConnectionId id, const Packet& packet, Channel channel = Channel::reliable,
              PacketCipher* cipher = nullptr);
    void disconnect(ConnectionId id);  // graceful: queued packets are sent first
    void flush();
    std::size_t connection_count() const { return peers_.size(); }

private:
    _ENetHost* host_ = nullptr;
    std::unordered_map<ConnectionId, _ENetPeer*> peers_;
    ConnectionId next_id_ = 1;
};

// Client side, used by the mock client in the tests and tools.
class EnetClient {
public:
    EnetClient();
    ~EnetClient();
    EnetClient(const EnetClient&) = delete;
    EnetClient& operator=(const EnetClient&) = delete;

    // Starts connecting; poll() until connected() or a timeout.
    bool connect(const std::string& host, std::uint16_t port);
    bool connected() const { return connected_; }
    bool disconnected() const { return disconnected_; }

    // Handles pending events; received packets are appended to inbox().
    void poll(std::uint32_t wait_ms = 0);
    bool send(const Packet& packet, Channel channel = Channel::reliable);
    // Sends raw bytes as one ENet packet (tests: garbage frames).
    bool send_raw(const std::vector<std::uint8_t>& bytes, Channel channel = Channel::reliable);
    void disconnect();

    // Encrypts from now on (after SMSG_ENCRYPTION_READY, spec 23 R29).
    void set_cipher(std::unique_ptr<PacketCipher> cipher) { cipher_ = std::move(cipher); }
    // Packets that could not be read or decrypted.
    std::size_t rejected() const { return rejected_; }

    // What went through the socket since connect(): UDP payload (packets, their
    // ENet headers, acknowledgements and resends) and datagrams.
    struct Traffic {
        std::uint64_t received_bytes = 0, sent_bytes = 0, received_packets = 0, sent_packets = 0;
    };
    Traffic traffic() const;

    std::vector<Packet>& inbox() { return inbox_; }

private:
    _ENetHost* host_ = nullptr;
    _ENetPeer* peer_ = nullptr;
    bool connected_ = false;
    bool disconnected_ = false;
    std::vector<Packet> inbox_;
    std::unique_ptr<PacketCipher> cipher_;
    std::size_t rejected_ = 0;
};

}  // namespace tf::net
