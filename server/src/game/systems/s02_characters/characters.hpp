// System 02 · Personajes (docs/sistemas/02-personajes.md): everything between
// entering the realm and playing, and back.
//
//   character_screen.cpp  CMSG_CHAR_ENUM, CMSG_CHAR_NAME_CHECK, CMSG_CHAR_CREATE,
//                         CMSG_CHAR_DELETE and the daily purge of deleted ones
//   world_entry.cpp       CMSG_PLAYER_LOGIN, CMSG_LOGOUT_REQUEST/CANCEL,
//                         disconnection and periodic saves
//   characters.cpp        install, update and the ICharacters contract
//
// Every database access runs on the characters DB worker; its callback comes
// back on the world thread and looks the session up again (it may be gone).
#pragma once

#include "common/session.hpp"
#include "game/core/contracts/s02_characters.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s02_characters/character_data.hpp"
#include "game/systems/s02_characters/character_part.hpp"

#include <cstdint>
#include <deque>
#include <functional>
#include <unordered_map>
#include <vector>

namespace tf {
class ITerrain;
class World;
}

namespace tf::characters {

// Configuration (server/config/worldserver.d/s02_characters.conf.dist).
struct Settings {
    std::int64_t per_realm = 10;
    std::uint8_t start_level = 1;
    std::int64_t creates_per_hour = 10;
    std::size_t name_checks_per_hour = 60;
    std::uint64_t enum_interval_ms = 2000;
    std::uint8_t delete_min_level = 5;
    std::int64_t delete_keep_days = 30;
    std::uint64_t purge_interval_ms = 24ull * 3600 * 1000;
    std::uint32_t logout_seconds = 20;
    std::uint64_t cut_stay_ms = 20'000;  // R42
    std::uint64_t save_interval_ms = 300'000;
    std::uint64_t login_timeout_ms = 10'000;
};

class Characters final : public ICharacters {
public:
    explicit Characters(World& world) : world_(world) {}

    bool install();
    void update();
    void shutdown();

    // ICharacters
    bool is_logging_out(const Player& player) const override;
    void cancel_logout(Player& player, LogoutCancelReason reason) override;
    void logout_now(Player& player) override;

    const CharacterData& data() const { return data_; }

private:
    // What 02 remembers of each session while it is in the character screen.
    struct ScreenState {
        std::uint64_t last_enum_ms = 0;
        bool enum_sent = false;
        std::uint64_t last_name_check_ms = 0;
        std::deque<std::uint64_t> name_checks;  // world clock of each check in the last hour
        bool login_pending = false;
        std::uint64_t login_token = 0;  // a callback with another token is stale
        std::uint64_t login_started_ms = 0;
    };
    // What 02 remembers of each character in the world.
    struct OnlineState {
        std::uint64_t logout_at_ms = 0;  // 0 = not logging out
        std::uint64_t next_save_ms = 0;
        std::uint64_t cut_ends_ms = 0;  // R42: its connection is cut and it leaves then; 0 = it has one
    };

    // character_screen.cpp
    void handle_char_enum(Session& session, Packet& packet);
    void handle_name_check(Session& session, Packet& packet);
    void handle_char_create(Session& session, Packet& packet);
    void handle_char_delete(Session& session, Packet& packet);
    void purge_expired();

    // world_entry.cpp
    void handle_player_login(Session& session, Packet& packet);
    void start_load(std::uint64_t session_id, ObjectGuid guid, std::uint64_t token);
    void finish_login(std::uint64_t session_id, ObjectGuid guid, std::uint64_t token, bool ok,
                      std::vector<CharacterPart::Apply> applies);
    void fail_login(Session& session, CharLoginFailure reason);
    // The session plays this character from now on, just loaded or not (R43).
    void enter(Session& session, Player& player, bool first_login, bool same_body);
    bool stays_in_fight(const Player& player) const;
    bool fix_position(Player& player);
    void send_home(Player& player, const ITerrain* terrain);
    void handle_logout_request(Session& session, Packet& packet);
    void handle_logout_cancel(Session& session, Packet& packet);
    void complete_logout(Player& player, const char* kind);
    // PlayerLeavingWorld, save and remove. `after_save` runs on a later tick,
    // once the save is written (used to load a character after kicking another).
    void leave_world(Player& player, const char* kind, std::function<void()> after_save = {});
    void on_session_closed(const SessionClosed& event);
    void on_entered_combat(const EnteredCombat& event);
    void update_world_entry();

    // characters.cpp
    void close_session(Session& session, SessionCloseReason reason);
    void foreign_guid(Session& session, Opcode opcode);

    World& world_;
    Settings settings_;
    CharacterData data_;
    std::unordered_map<std::uint64_t, ScreenState> sessions_;
    std::unordered_map<ObjectGuid, OnlineState, ObjectGuidHash> online_;
    std::vector<std::function<void()>> after_saves_;  // ready to run on the next update
    std::uint64_t next_purge_ms_ = 0;
    std::uint64_t next_login_token_ = 1;
};

}  // namespace tf::characters
