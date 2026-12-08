#include "common/net/enet_transport.hpp"

#include <enet/enet.h>

#include <cstdlib>
#include <cstring>
#include <mutex>
#include <optional>

namespace tf::net {

namespace {

void ensure_enet() {
    static std::once_flag once;
    std::call_once(once, [] {
        enet_initialize();
        std::atexit(enet_deinitialize);
    });
}

ENetPacket* make_enet_packet(const Packet& packet, Channel channel) {
    const auto bytes = frame(packet);
    const enet_uint32 flags = channel == Channel::reliable ? ENET_PACKET_FLAG_RELIABLE : 0;
    return enet_packet_create(bytes.data(), bytes.size(), flags);
}

std::string address_text(const ENetAddress& address) {
    char buffer[64] = {};
    enet_address_get_host_ip(&address, buffer, sizeof(buffer));
    return buffer;
}

}  // namespace

std::vector<std::uint8_t> frame(const Packet& packet) {
    const auto& payload = packet.payload.data();
    const auto header = encode_header({packet.opcode, static_cast<std::uint16_t>(payload.size())});
    std::vector<std::uint8_t> bytes(header.begin(), header.end());
    bytes.insert(bytes.end(), payload.begin(), payload.end());
    return bytes;
}

std::optional<Packet> unframe(const std::uint8_t* data, std::size_t size) {
    if (size < kHeaderSize) return std::nullopt;
    const auto header = decode_header(std::span(data, size));
    if (!header || header->size != size - kHeaderSize) return std::nullopt;
    Packet packet{header->opcode, {}};
    packet.payload = ByteBuffer(std::span(data + kHeaderSize, size - kHeaderSize));
    return packet;
}

// ---------------------------------------------------------------- server ---

EnetServer::EnetServer() { ensure_enet(); }

EnetServer::~EnetServer() {
    if (host_) {
        for (auto& [id, peer] : peers_) enet_peer_reset(peer);
        enet_host_destroy(host_);
    }
}

bool EnetServer::start(const std::string& bind_address, std::uint16_t port, std::size_t max_connections) {
    ENetAddress address{};
    if (enet_address_set_host_ip(&address, bind_address.c_str()) != 0) return false;
    address.port = port;
    host_ = enet_host_create(&address, max_connections, kChannelCount, 0, 0);
    return host_ != nullptr;
}

std::uint16_t EnetServer::port() const { return host_ ? host_->address.port : 0; }

void EnetServer::poll(const ServerEvents& events) {
    if (!host_) return;
    ENetEvent event;
    while (enet_host_service(host_, &event, 0) > 0) {
        switch (event.type) {
            case ENET_EVENT_TYPE_CONNECT: {
                const ConnectionId id = next_id_++;
                event.peer->data = reinterpret_cast<void*>(static_cast<std::uintptr_t>(id));
                peers_[id] = event.peer;
                if (events.on_connect) events.on_connect(id, address_text(event.peer->address));
                break;
            }
            case ENET_EVENT_TYPE_RECEIVE: {
                const auto id = static_cast<ConnectionId>(reinterpret_cast<std::uintptr_t>(event.peer->data));
                auto packet = unframe(event.packet->data, event.packet->dataLength);
                enet_packet_destroy(event.packet);
                if (!packet) {
                    if (events.on_malformed) events.on_malformed(id);
                    disconnect(id);
                } else if (events.on_packet) {
                    events.on_packet(id, std::move(*packet));
                }
                break;
            }
            case ENET_EVENT_TYPE_DISCONNECT: {
                const auto id = static_cast<ConnectionId>(reinterpret_cast<std::uintptr_t>(event.peer->data));
                peers_.erase(id);
                if (events.on_disconnect) events.on_disconnect(id);
                break;
            }
            default:
                break;
        }
    }
}

bool EnetServer::send(ConnectionId id, const Packet& packet, Channel channel) {
    auto it = peers_.find(id);
    if (it == peers_.end()) return false;
    return enet_peer_send(it->second, static_cast<enet_uint8>(channel), make_enet_packet(packet, channel)) == 0;
}

void EnetServer::disconnect(ConnectionId id) {
    auto it = peers_.find(id);
    if (it != peers_.end()) enet_peer_disconnect_later(it->second, 0);
}

void EnetServer::flush() {
    if (host_) enet_host_flush(host_);
}

// ---------------------------------------------------------------- client ---

EnetClient::EnetClient() { ensure_enet(); }

EnetClient::~EnetClient() {
    if (peer_) enet_peer_reset(peer_);
    if (host_) enet_host_destroy(host_);
}

bool EnetClient::connect(const std::string& host, std::uint16_t port) {
    host_ = enet_host_create(nullptr, 1, kChannelCount, 0, 0);
    if (!host_) return false;
    ENetAddress address{};
    if (enet_address_set_host(&address, host.c_str()) != 0) return false;
    address.port = port;
    peer_ = enet_host_connect(host_, &address, kChannelCount, 0);
    return peer_ != nullptr;
}

void EnetClient::poll(std::uint32_t wait_ms) {
    if (!host_) return;
    ENetEvent event;
    while (enet_host_service(host_, &event, wait_ms) > 0) {
        wait_ms = 0;
        switch (event.type) {
            case ENET_EVENT_TYPE_CONNECT:
                connected_ = true;
                break;
            case ENET_EVENT_TYPE_RECEIVE: {
                if (auto packet = unframe(event.packet->data, event.packet->dataLength)) {
                    inbox_.push_back(std::move(*packet));
                }
                enet_packet_destroy(event.packet);
                break;
            }
            case ENET_EVENT_TYPE_DISCONNECT:
                connected_ = false;
                disconnected_ = true;
                peer_ = nullptr;
                break;
            default:
                break;
        }
    }
}

bool EnetClient::send(const Packet& packet, Channel channel) {
    if (!peer_ || !connected_) return false;
    const bool ok = enet_peer_send(peer_, static_cast<enet_uint8>(channel), make_enet_packet(packet, channel)) == 0;
    enet_host_flush(host_);
    return ok;
}

void EnetClient::disconnect() {
    if (peer_) enet_peer_disconnect(peer_, 0);
}

}  // namespace tf::net
