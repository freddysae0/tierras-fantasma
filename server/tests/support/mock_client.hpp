// Mock of the Godot client over the real wire: HTTPS/HTTP + JSON to the
// authserver, then ENet + opcodes to the worldserver. Used by the end-to-end
// tests and by the tf_mockclient tool to poke a locally running server.
//
//     MockClient client("http://127.0.0.1:7400");
//     client.register_account("aldara", "secreto123");
//     client.logon("aldara", "secreto123");
//     auto ticket = client.request_ticket(1);
//     client.connect_world(ticket->address, ticket->port);
//     client.auth_session(ticket->ticket);
//     auto reply = client.wait_for(tf::Opcode::SMSG_AUTH_RESPONSE, pump);
#pragma once

#include "common/net/enet_transport.hpp"
#include "common/opcodes.hpp"

#include <nlohmann/json.hpp>

#include <chrono>
#include <functional>
#include <optional>
#include <string>

namespace tf::test {

struct Ticket {
    std::string ticket;
    std::string address;
    std::uint16_t port = 0;
};

class MockClient {
public:
    // base_url "http://127.0.0.1:7400" or "https://host:7400".
    // verify_tls=false accepts self-signed certificates (local development only).
    explicit MockClient(std::string base_url, bool verify_tls = true, std::uint32_t client_version = kProtocolVersion);

    // --- authserver (HTTP) ---
    nlohmann::json register_account(const std::string& username, const std::string& password);
    nlohmann::json logon(const std::string& username, const std::string& password);  // keeps the token
    nlohmann::json realms();
    std::optional<Ticket> request_ticket(std::uint32_t realm_id);
    // Account routes of 01 (Bearer = the token kept by logon()).
    nlohmann::json change_password(const std::string& current_password, const std::string& new_password);
    nlohmann::json request_deletion(const std::string& password);
    nlohmann::json recovery_request(const std::string& email);
    nlohmann::json recovery_confirm(const std::string& email, const std::string& code, const std::string& new_password);
    const std::string& session_token() const { return session_token_; }
    int last_status() const { return last_status_; }

    // --- worldserver (ENet) ---
    // pump runs between polls: in-process tests pass a lambda that ticks the
    // World; against a real server it can be empty.
    using Pump = std::function<void()>;
    bool connect_world(const std::string& address, std::uint16_t port, const Pump& pump = {},
                       std::chrono::milliseconds timeout = std::chrono::milliseconds(3000));
    void send(Opcode opcode, const std::function<void(ByteBuffer&)>& write = {},
              net::Channel channel = net::Channel::reliable);
    // CMSG_AUTH_SESSION with the ticket the authserver returned (hex in JSON, raw bytes on the wire).
    void auth_session(const std::string& ticket_hex);
    std::optional<Packet> wait_for(Opcode opcode, const Pump& pump = {},
                                   std::chrono::milliseconds timeout = std::chrono::milliseconds(3000));
    // Spec 23 R28-R29: CMSG_ENCRYPTION_START in clear, then every packet sealed.
    // True once SMSG_ENCRYPTION_READY arrived and decrypted.
    bool start_encryption(const std::string& ticket_hex, const Pump& pump = {},
                          std::chrono::milliseconds timeout = std::chrono::milliseconds(3000));
    // Raw bytes as one ENet packet (garbage frames in tests).
    void send_raw(const std::vector<std::uint8_t>& bytes) { world_.send_raw(bytes); }
    bool disconnected() const { return world_.disconnected(); }
    void disconnect() { world_.disconnect(); }

private:
    nlohmann::json post(const std::string& path, const nlohmann::json& body);

    std::string base_url_;
    bool verify_tls_;
    std::uint32_t client_version_;
    std::string session_token_;
    int last_status_ = 0;
    net::EnetClient world_;
};

}  // namespace tf::test
