// ENet transport (docs/sistemas/23-protocolo-de-red.md).
//
// One protocol packet per ENet packet: header (opcode u16 + size u16) followed
// by the payload. Two channels:
//   channel 0 = reliable and ordered (almost everything)
//   channel 1 = unreliable and sequenced (movement: a newer one replaces an older one)
//
// Everything is non-blocking: poll() is called once per tick from the world
// thread, so the network never runs on its own thread and never races the world.
#pragma once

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
    // Called for frames that do not parse (the connection is closed afterwards).
    std::function<void(ConnectionId)> on_malformed;
};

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

    bool send(ConnectionId id, const Packet& packet, Channel channel = Channel::reliable);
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
    void disconnect();

    std::vector<Packet>& inbox() { return inbox_; }

private:
    _ENetHost* host_ = nullptr;
    _ENetPeer* peer_ = nullptr;
    bool connected_ = false;
    bool disconnected_ = false;
    std::vector<Packet> inbox_;
};

}  // namespace tf::net
