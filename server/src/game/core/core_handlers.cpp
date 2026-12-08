#include "game/core/core_handlers.hpp"

#include "common/crypto.hpp"
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s01_accounts.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/world.hpp"

#include <cmath>

namespace tf {

namespace {

// ------------------------------------------------ default services ---

// Naive visibility: every entity of the same map within the radius. The real
// one (grids and cells, docs/sistemas/21) replaces it by providing IVisibility.
class SimpleVisibility final : public IVisibility {
public:
    explicit SimpleVisibility(World& world) : world_(world) {}

    std::vector<Player*> players_near(const Position& position, float radius) override {
        std::vector<Player*> out;
        world_.for_each_player([&](Player& p) {
            if (p.position.map_id == position.map_id && centre_distance(p.position, position) <= radius) out.push_back(&p);
        });
        return out;
    }

    std::vector<Entity*> entities_near(const Position& position, float radius) override {
        std::vector<Entity*> out;
        for (Player* p : players_near(position, radius)) out.push_back(p);
        world_.for_each_creature([&](Creature& c) {
            if (c.position.map_id == position.map_id && centre_distance(c.position, position) <= radius) out.push_back(&c);
        });
        return out;
    }

    void send_to_nearby(const Entity& source, const Packet& packet, bool include_self) override {
        for (Player* p : players_near(source.position, kDefaultVisibility)) {
            if (!include_self && p->guid() == source.guid()) continue;
            world_.send_to(*p, packet);
        }
    }

    float distance(const Entity& a, const Entity& b) const override {
        const float d = centre_distance(a.position, b.position) - a.radius - b.radius;
        return d > 0.0f ? d : 0.0f;
    }

    void relocate(Entity& entity, const Position& to) override { entity.position = to; }

private:
    static constexpr float kDefaultVisibility = 40.0f;  // tiles
    static float centre_distance(const Position& a, const Position& b) { return std::hypot(a.x - b.x, a.y - b.y); }
    World& world_;
};

class FlatTerrain final : public ITerrain {
public:
    TerrainInfo at(std::uint32_t, float, float) const override { return {}; }
    bool is_walkable(std::uint32_t, float, float) const override { return true; }
    std::uint64_t seed(std::uint32_t) const override { return 0; }
};

// ------------------------------------------------ CMSG_AUTH_SESSION ---

// SMSG_AUTH_RESPONSE: result, access_level, reconnect_ticket (empty until
// system 01 implements reconnection).
void send_auth_response(Session& session, AuthResult result, std::uint8_t access_level) {
    ByteBuffer payload;
    payload.write_u8(static_cast<std::uint8_t>(result));
    payload.write_u8(access_level);
    payload.write_bytes({});
    session.send({Opcode::SMSG_AUTH_RESPONSE, std::move(payload)});
    if (result != AuthResult::AUTH_OK) session.request_close();
}

void handle_auth_session(World& world, Session& session, Packet& packet) {
    const auto ticket = packet.payload.read_bytes(64);
    const auto version = packet.payload.read_u32();
    if (!ticket || !version || ticket->size() != 32) {
        metrics().increment("auth_session.malformed");
        send_auth_response(session, AuthResult::AUTH_INVALID_TICKET, 0);
        return;
    }
    if (*version != world.settings().client_version) {
        send_auth_response(session, AuthResult::AUTH_VERSION_INVALID, 0);
        return;
    }

    // The ticket is consumed in one UPDATE: two connections with the same
    // ticket cannot both succeed. The check runs on the auth DB worker; the
    // answer comes back on the world thread (the session may be gone by then).
    struct Result {
        std::uint32_t account_id = 0;
        std::uint8_t access_level = 0;
        AuthGateResult gate;  // system 01's verdict (ban, suspension, realm level)
    };
    auto result = std::make_shared<Result>();
    const auto hash = ticket_hash(crypto::to_hex(*ticket));
    const auto session_id = session.id();
    const auto realm = world.settings().realm_id;  // a ticket for another realm does not match
    // Optional hook of system 01 (contracts/s01_accounts.hpp). Services live as
    // long as the world, so the raw pointer is safe inside the job.
    IAuthGate* gate = world.services().get<IAuthGate>();
    world.auth_db().post(
        [hash, realm, result, gate](db::Database& db) {
            auto stmt = db.prepare(
                "UPDATE realm_ticket SET used_at = ?1"
                " WHERE ticket_hash = ?2 AND realm_id = ?3 AND used_at IS NULL AND expires_at >= ?1"
                " RETURNING account_id");
            stmt.bind(1, db::unix_now()).bind(2, hash).bind(3, realm);
            if (!stmt.step()) return;
            result->account_id = static_cast<std::uint32_t>(stmt.column_int(0));
            stmt.reset();
            auto level = db.prepare("SELECT access_level FROM account WHERE id = ?1");
            level.bind(1, result->account_id);
            if (level.step()) result->access_level = static_cast<std::uint8_t>(level.column_int(0));
            if (gate) {
                result->gate = gate->check_account(db, result->account_id, realm);
                result->access_level = result->gate.access_level;
            }
        },
        [&world, session_id, result, gate] {
            Session* target = world.find_session(session_id);
            if (!target) return;
            if (result->account_id == 0) {
                metrics().increment("auth_session.rejected");
                log::info("auth_session.rejected", {{"session", session_id}});
                send_auth_response(*target, AuthResult::AUTH_INVALID_TICKET, 0);
                return;
            }
            if (result->gate.result != AuthResult::AUTH_OK) {
                metrics().increment("auth_session.refused");
                log::info("auth_session.refused", {{"session", session_id}, {"account_id", result->account_id}});
                send_auth_response(*target, result->gate.result, 0);
                return;
            }
            target->set_account_id(result->account_id);
            target->set_access_level(result->access_level);
            target->set_state(SessionState::authenticated);
            if (gate) gate->on_authenticated(*target, result->gate);
            metrics().increment("auth_session.accepted");
            log::info("auth_session.accepted", {{"session", session_id}, {"account_id", result->account_id}});
            send_auth_response(*target, AuthResult::AUTH_OK, result->access_level);
        });
}

}  // namespace

std::string ticket_hash(const std::string& ticket_hex) { return crypto::to_hex(crypto::sha256(ticket_hex)); }

void install_core(World& world) {
    world.opcodes().add(Opcode::CMSG_PING, SessionState::unauthenticated, handle_ping);
    world.opcodes().add(Opcode::CMSG_AUTH_SESSION, SessionState::unauthenticated,
                        [&world](Session& session, Packet& packet) { handle_auth_session(world, session, packet); });
    world.services().provide<IVisibility>(std::make_shared<SimpleVisibility>(world));
    world.services().provide<ITerrain>(std::make_shared<FlatTerrain>());
}

}  // namespace tf
