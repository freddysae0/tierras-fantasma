#include "tests/support/mock_client.hpp"

#include "common/crypto.hpp"
#include "common/tls_init.hpp"

#include <httplib.h>

#include <algorithm>
#include <thread>

namespace tf::test {

using nlohmann::json;

MockClient::MockClient(std::string base_url, bool verify_tls, std::uint32_t client_version)
    : base_url_(std::move(base_url)), verify_tls_(verify_tls), client_version_(client_version) {
    crypto::init_mbedtls();
}

json MockClient::post(const std::string& path, const json& body) {
    httplib::Client http(base_url_);
    http.enable_server_certificate_verification(verify_tls_);
    httplib::Headers headers;
    if (!session_token_.empty()) headers.emplace("Authorization", "Bearer " + session_token_);
    auto res = http.Post(path, headers, body.dump(), "application/json");
    if (!res) {
        last_status_ = 0;
        return json::object();
    }
    last_status_ = res->status;
    auto parsed = json::parse(res->body, nullptr, false);
    return parsed.is_discarded() ? json::object() : parsed;
}

json MockClient::register_account(const std::string& username, const std::string& password) {
    // The declarations of 01 R4 with the default versions (Auth.PrivacyVersion/RulesVersion = 1).
    return post("/v1/register", {{"username", username},
                                 {"password", password},
                                 {"client_version", client_version_},
                                 {"age_confirmed", true},
                                 {"privacy_version", "1"},
                                 {"rules_version", "1"}});
}

json MockClient::change_password(const std::string& current_password, const std::string& new_password) {
    return post("/v1/account/password", {{"current_password", current_password}, {"new_password", new_password}});
}

json MockClient::request_deletion(const std::string& password) { return post("/v1/account/delete", {{"password", password}}); }

json MockClient::recovery_request(const std::string& email) { return post("/v1/account/recovery/request", {{"email", email}}); }

json MockClient::recovery_confirm(const std::string& email, const std::string& code, const std::string& new_password) {
    return post("/v1/account/recovery/confirm", {{"email", email}, {"code", code}, {"new_password", new_password}});
}

json MockClient::logon(const std::string& username, const std::string& password) {
    auto reply = post("/v1/logon", {{"username", username}, {"password", password}, {"client_version", client_version_}});
    if (reply.value("result", "") == "LOGON_OK") session_token_ = reply.value("session_token", "");
    return reply;
}

json MockClient::realms() {
    httplib::Client http(base_url_);
    http.enable_server_certificate_verification(verify_tls_);
    auto res = http.Get("/v1/realms", httplib::Headers{{"Authorization", "Bearer " + session_token_}});
    last_status_ = res ? res->status : 0;
    if (!res) return json::object();
    auto parsed = json::parse(res->body, nullptr, false);
    return parsed.is_discarded() ? json::object() : parsed;
}

std::optional<Ticket> MockClient::request_ticket(std::uint32_t realm_id) {
    auto reply = post("/v1/realm-ticket", {{"realm_id", realm_id}});
    if (reply.value("result", "") != "TICKET_OK") return std::nullopt;
    return Ticket{reply["ticket"], reply["address"], reply["port"].get<std::uint16_t>()};
}

bool MockClient::connect_world(const std::string& address, std::uint16_t port, const Pump& pump,
                               std::chrono::milliseconds timeout) {
    if (!world_.connect(address, port)) return false;
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    while (!world_.connected() && std::chrono::steady_clock::now() < deadline) {
        world_.poll(1);
        if (pump) pump();
    }
    return world_.connected();
}

void MockClient::send(Opcode opcode, const std::function<void(ByteBuffer&)>& write, net::Channel channel) {
    Packet packet{opcode, {}};
    if (write) write(packet.payload);
    world_.send(packet, channel);
}

void MockClient::auth_session(const std::string& ticket_hex) {
    const auto ticket = crypto::from_hex(ticket_hex).value_or(crypto::Bytes{});
    send(Opcode::CMSG_AUTH_SESSION, [&](ByteBuffer& b) {
        b.write_bytes(ticket);
        b.write_u32(client_version_);
    });
}

bool MockClient::start_encryption(const std::string& ticket_hex, const Pump& pump, std::chrono::milliseconds timeout) {
    const auto hash = crypto::sha256(ticket_hex);  // H: the bytes of ticket_hash
    auto keys = net::derive_session_keys(hash);
    const auto ticket_id = net::ticket_id_of(hash);
    const auto proof = net::key_proof(keys, ticket_id);
    send(Opcode::CMSG_ENCRYPTION_START, [&](ByteBuffer& b) {
        b.write_bytes(ticket_id);
        b.write_bytes(proof);
    });
    world_.set_cipher(std::make_unique<net::PacketCipher>(std::move(keys), net::CipherSide::client));
    return wait_for(Opcode::SMSG_ENCRYPTION_READY, pump, timeout).has_value();
}

std::optional<Packet> MockClient::wait_for(Opcode opcode, const Pump& pump, std::chrono::milliseconds timeout) {
    const auto deadline = std::chrono::steady_clock::now() + timeout;
    for (;;) {
        auto& inbox = world_.inbox();
        auto it = std::find_if(inbox.begin(), inbox.end(), [&](const Packet& p) { return p.opcode == opcode; });
        if (it != inbox.end()) {
            Packet packet = std::move(*it);
            inbox.erase(it);
            return packet;
        }
        if (std::chrono::steady_clock::now() >= deadline || world_.disconnected()) return std::nullopt;
        world_.poll(1);
        if (pump) pump();
    }
}

}  // namespace tf::test
