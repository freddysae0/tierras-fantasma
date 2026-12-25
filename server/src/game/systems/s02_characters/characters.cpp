#include "game/systems/s02_characters/characters.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/world.hpp"

#include <algorithm>

namespace tf::characters {

bool Characters::install() {
    const auto& config = world_.config();
    settings_.per_realm = std::clamp<std::int64_t>(config.get_int("Characters.PerRealm", 10), 1, 10);
    settings_.start_level = static_cast<std::uint8_t>(std::clamp<std::int64_t>(config.get_int("Characters.StartLevel", 1), 1, 60));
    settings_.creates_per_hour = std::max<std::int64_t>(1, config.get_int("Characters.CreatesPerHour", 10));
    settings_.name_checks_per_hour = static_cast<std::size_t>(std::max<std::int64_t>(1, config.get_int("Characters.NameChecksPerHour", 60)));
    settings_.enum_interval_ms = static_cast<std::uint64_t>(std::max<std::int64_t>(0, config.get_int("Characters.EnumIntervalMs", 2000)));
    settings_.delete_min_level = static_cast<std::uint8_t>(std::clamp<std::int64_t>(config.get_int("Characters.DeleteMinLevel", 5), 1, 255));
    settings_.delete_keep_days = std::max<std::int64_t>(0, config.get_int("Characters.DeleteKeepDays", 30));
    settings_.purge_interval_ms = static_cast<std::uint64_t>(std::max<std::int64_t>(1, config.get_int("Characters.PurgeIntervalHours", 24))) * 3600 * 1000;
    settings_.logout_seconds = static_cast<std::uint32_t>(std::clamp<std::int64_t>(config.get_int("Characters.LogoutSeconds", 20), 0, 255));
    settings_.cut_stay_ms = static_cast<std::uint64_t>(std::clamp<std::int64_t>(config.get_int("Characters.CutStaySeconds", 20), 0, 60)) * 1000;
    settings_.save_interval_ms = static_cast<std::uint64_t>(std::max<std::int64_t>(1, config.get_int("Characters.SaveIntervalSeconds", 300))) * 1000;
    settings_.login_timeout_ms = static_cast<std::uint64_t>(std::max<std::int64_t>(1, config.get_int("Characters.LoginTimeoutSeconds", 10))) * 1000;

    // Content: races and classes are shared with the client (shared/data).
    ContentStore shared(config.get_string("World.SharedDataDir", TF_SHARED_DATA_DIR));
    auto characters = shared.load("characters.json");
    auto starts = world_.content().load("s02_characters/start_positions.json");
    auto names = world_.content().load("s02_characters/names.json");
    std::vector<std::string> errors = shared.errors();
    if (characters && starts && names) data_.load(*characters, *starts, *names, errors);
    if (!errors.empty()) {
        for (const auto& error : errors) log::error("characters.content_error", {{"error", error}});
        return false;
    }

    world_.characters().add_part(make_base_part(world_));

    auto& opcodes = world_.opcodes();
    auto bind = [this](void (Characters::*handler)(Session&, Packet&)) {
        return [this, handler](Session& session, Packet& packet) { (this->*handler)(session, packet); };
    };
    opcodes.add(Opcode::CMSG_CHAR_ENUM, SessionState::authenticated, bind(&Characters::handle_char_enum));
    opcodes.add(Opcode::CMSG_CHAR_NAME_CHECK, SessionState::authenticated, bind(&Characters::handle_name_check));
    opcodes.add(Opcode::CMSG_CHAR_CREATE, SessionState::authenticated, bind(&Characters::handle_char_create));
    opcodes.add(Opcode::CMSG_CHAR_DELETE, SessionState::authenticated, bind(&Characters::handle_char_delete));
    opcodes.add(Opcode::CMSG_PLAYER_LOGIN, SessionState::authenticated, bind(&Characters::handle_player_login));
    opcodes.add(Opcode::CMSG_LOGOUT_REQUEST, SessionState::in_world, bind(&Characters::handle_logout_request));
    opcodes.add(Opcode::CMSG_LOGOUT_CANCEL, SessionState::in_world, bind(&Characters::handle_logout_cancel));

    world_.events().subscribe<SessionClosed>([this](const SessionClosed& e) { on_session_closed(e); });
    world_.events().subscribe<EnteredCombat>([this](const EnteredCombat& e) { on_entered_combat(e); });
    return true;
}

void Characters::update() {
    update_world_entry();
    if (world_.now_ms() >= next_purge_ms_) {
        next_purge_ms_ = world_.now_ms() + settings_.purge_interval_ms;
        purge_expired();
    }
}

void Characters::shutdown() {
    // The core saves every Player after this: they are saved as offline.
    world_.for_each_player([](Player& player) {
        if (auto* info = player.get<CharacterInfo>()) info->online = false;
    });
}

// ------------------------------------------------------ ICharacters ---

bool Characters::is_logging_out(const Player& player) const {
    auto it = online_.find(player.guid());
    return it != online_.end() && it->second.logout_at_ms != 0;
}

void Characters::cancel_logout(Player& player, LogoutCancelReason reason) {
    auto it = online_.find(player.guid());
    if (it == online_.end() || it->second.logout_at_ms == 0) return;
    it->second.logout_at_ms = 0;
    ByteBuffer payload;
    payload.write_u8(static_cast<std::uint8_t>(reason));
    world_.send_to(player, {Opcode::SMSG_LOGOUT_CANCEL_ACK, std::move(payload)});
    const char* why = reason == LogoutCancelReason::COMBAT ? "combat" : "requested";
    log::info("character.logout_cancelled", {{"guid", player.guid().raw}, {"reason", why}});
}

void Characters::logout_now(Player& player) { complete_logout(player, "kicked"); }

// ---------------------------------------------------------- helpers ---

void Characters::close_session(Session& session, SessionCloseReason reason) {
    ByteBuffer payload;
    payload.write_u8(static_cast<std::uint8_t>(reason));
    session.send({Opcode::SMSG_SESSION_CLOSED, std::move(payload)});
    session.request_close();
}

// A guid of another account (TrinityCore kicks too): close and leave a trace.
void Characters::foreign_guid(Session& session, Opcode opcode) {
    metrics().increment("security.foreign_guid");
    log::warn("security.foreign_guid",
              {{"account_id", session.account_id()}, {"opcode", static_cast<std::uint32_t>(opcode)}});
    close_session(session, SessionCloseReason::PROTOCOL_ERROR);
}

}  // namespace tf::characters
