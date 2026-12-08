#include "game/systems/s23_network/network_guard.hpp"

#include "common/crypto.hpp"
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/world.hpp"

#include <memory>
#include <optional>
#include <string>

namespace tf::network {

using namespace tf::net;  // PacketCipher, SessionKeys, derive_session_keys...

NetworkGuard::NetworkGuard(World& world, NetworkSettings settings, OpcodeLimits limits)
    : world_(world), settings_(settings), limits_(std::move(limits)) {}

NetworkGuard::SessionNet& NetworkGuard::state_of(std::uint64_t session_id) {
    auto [it, inserted] = sessions_.try_emplace(session_id);
    if (inserted) it->second.last_received_ms = world_.now_ms();
    return it->second;
}

void NetworkGuard::on_session_opened(std::uint64_t session_id) { state_of(session_id); }

void NetworkGuard::on_session_closed(std::uint64_t session_id) { sessions_.erase(session_id); }

bool NetworkGuard::encrypted(std::uint64_t session_id) const {
    auto it = sessions_.find(session_id);
    return it != sessions_.end() && it->second.encrypted;
}

// ------------------------------------------------------- every packet ---

bool NetworkGuard::allow(Session& session, const Packet& packet) {
    SessionNet& net = state_of(session.id());
    const auto now = world_.now_ms();
    net.last_received_ms = now;

    // R31: with encryption required, a plain session may only start it (or ping).
    if (settings_.encrypt_packets && !net.encrypted && packet.opcode != Opcode::CMSG_ENCRYPTION_START &&
        packet.opcode != Opcode::CMSG_PING) {
        metrics().increment("net.encryption.required");
        log::warn("net.encryption.required", {{"session_id", session.id()}, {"opcode", opcode_name(packet.opcode)}});
        session.close(SessionCloseReason::PROTOCOL_ERROR);
        return false;
    }

    // R21: opcodes per second.
    const auto& limit = limits_.limit_for(packet.opcode);
    const auto count = net.counter.count(packet.opcode, now);
    if (count <= limit.per_second) return true;

    metrics().increment(std::string("net.limit.rate.") + limit_policy_name(limit.policy));
    if (count == limit.per_second + 1) {  // once per opcode and second, not per packet
        log::warn("net.limit.rate", {{"session_id", session.id()},
                                     {"opcode", opcode_name(packet.opcode)},
                                     {"policy", limit_policy_name(limit.policy)},
                                     {"per_second", static_cast<std::int64_t>(limit.per_second)}});
    }
    switch (limit.policy) {
        case LimitPolicy::log: return true;
        case LimitPolicy::drop: return false;
        case LimitPolicy::kick: session.close(SessionCloseReason::PROTOCOL_ERROR); return false;
    }
    return false;
}

// ------------------------------------------------------- every tick ---

void NetworkGuard::update() {
    const auto now = world_.now_ms();
    for (auto it = sessions_.begin(); it != sessions_.end();) {
        Session* session = world_.find_session(it->first);
        if (!session) {
            it = sessions_.erase(it);
            continue;
        }
        if (session->close_requested()) {
            ++it;
            continue;
        }

        // R20: input queue limits (what the session could not process yet).
        if (session->pending() > settings_.max_queued_packets || session->pending_bytes() > settings_.max_queued_bytes) {
            metrics().increment("net.limit.queue_overflow");
            log::warn("net.limit.queue_overflow", {{"session_id", session->id()},
                                                   {"packets", session->pending()},
                                                   {"bytes", session->pending_bytes()}});
            session->close(SessionCloseReason::PROTOCOL_ERROR);
            ++it;
            continue;
        }

        // R22: idle timeouts (unauthenticated belongs to system 01, R25).
        std::chrono::seconds limit{0};
        if (session->state() == SessionState::authenticated) limit = settings_.character_select_idle;
        if (session->state() == SessionState::in_world) limit = settings_.in_world_idle;
        const auto idle_ms = now - it->second.last_received_ms;
        if (limit.count() > 0 && idle_ms >= static_cast<std::uint64_t>(limit.count()) * 1000) {
            const char* state = session_state_name(session->state());
            metrics().increment(std::string("net.limit.idle.") + state);
            log::info("net.limit.idle", {{"session_id", session->id()}, {"state", state}, {"idle_ms", idle_ms}});
            session->close(SessionCloseReason::IDLE);
        }
        ++it;
    }
}

// --------------------------------------------------- encryption start ---

void NetworkGuard::handle_encryption_start(Session& session, Packet& packet) {
    SessionNet& net = state_of(session.id());
    const auto ticket_id = packet.payload.read_bytes(kTicketIdSize);
    const auto proof = packet.payload.read_bytes(32);
    if (net.encryption_started || !ticket_id || !proof || ticket_id->size() != kTicketIdSize || proof->size() != 32) {
        metrics().increment("net.encryption.rejected");
        log::warn("net.encryption.rejected", {{"session_id", session.id()},
                                              {"reason", net.encryption_started ? "repeated" : "malformed"}});
        session.close(SessionCloseReason::PROTOCOL_ERROR);
        return;
    }
    net.encryption_started = true;

    // The ticket is looked up by the prefix of its hash (ticket_id = 8 bytes of
    // H, the hex prefix of ticket_hash). Starting does not consume the ticket:
    // CMSG_AUTH_SESSION does, encrypted, through the core handler.
    struct Result {
        std::optional<SessionKeys> keys;
    };
    auto result = std::make_shared<Result>();
    const std::string prefix = crypto::to_hex(*ticket_id);
    const auto realm = world_.settings().realm_id;
    const auto client_proof = *proof;
    world_.auth_db().post(
        [prefix, realm, client_proof, result](db::Database& db) {
            auto stmt = db.prepare(
                "SELECT ticket_hash FROM realm_ticket"
                " WHERE ticket_hash >= ?1 AND ticket_hash < ?2 AND realm_id = ?3"
                " AND used_at IS NULL AND expires_at >= ?4");
            stmt.bind(1, prefix).bind(2, prefix + "g").bind(3, realm).bind(4, db::unix_now());
            while (stmt.step()) {
                const auto hash = crypto::from_hex(stmt.column_text(0));
                if (!hash || hash->size() != 32) continue;
                auto keys = derive_session_keys(*hash);
                if (crypto::equal_constant_time(key_proof(keys, ticket_id_of(*hash)), client_proof)) {
                    result->keys = std::move(keys);
                    return;
                }
            }
        },
        [this, session_id = session.id(), result] {
            Session* target = world_.find_session(session_id);
            if (!target || target->close_requested()) return;
            if (!result->keys) {
                metrics().increment("net.encryption.rejected");
                log::info("net.encryption.rejected", {{"session_id", session_id}, {"reason", "bad_proof"}});
                target->close(SessionCloseReason::PROTOCOL_ERROR);  // in clear: there is no key
                return;
            }
            target->set_cipher(std::make_shared<PacketCipher>(std::move(*result->keys), CipherSide::server));
            state_of(session_id).encrypted = true;
            metrics().increment("net.encryption.started");
            log::info("net.encryption.started", {{"session_id", session_id}});
            target->send(Packet{Opcode::SMSG_ENCRYPTION_READY, {}});  // the first sealed packet
        });
}

}  // namespace tf::network
