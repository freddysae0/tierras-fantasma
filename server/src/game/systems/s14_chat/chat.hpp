// The chat service of system 14 (docs/sistemas/14-chat.md): implements IChat
// and the chat opcodes.
//
// A CMSG_MESSAGECHAT goes through these steps, in this order:
//   1. parse and chat type             -> INVALID_TYPE
//   2. clean the text (R3), length (R2) -> dropped if empty, TOO_LONG
//   3. ".command" -> ICommands (19); if it is not a command, it goes on as chat
//   4. mute (R28, IAccounts of 01)      -> MUTED with the seconds left
//   5. anti-flood (R24) and repetition (R25) -> THROTTLED, DUPLICATE
//   6. route: who receives it (radius, whisper target, group, guild, channel)
//   7. filter (R18-R22)                 -> FILTERED (nobody gets it) or masked
//   8. deliver: language of the other faction (R7-R8), ignore lists (R17),
//      moderation log (R40), ChatMessageSent, metrics and a log line without text.
#pragma once

#include "common/config.hpp"
#include "common/opcodes.hpp"
#include "common/session.hpp"
#include "game/core/contracts/s14_chat.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s14_chat/chat_filter.hpp"
#include "game/systems/s14_chat/chat_language.hpp"
#include "game/systems/s14_chat/chat_limits.hpp"

#include <chrono>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <vector>

namespace tf {
class World;
}

namespace tf::s14 {

struct ChatSettings {
    std::size_t max_length = 255;
    float say_radius = 20.0f;
    float yell_radius = 80.0f;
    RateRule local{5, 10'000};    // say, yell, emote
    RateRule global{1, 10'000};   // faction and channels
    RateRule whisper{10, 10'000};
    RateRule group{10, 10'000};   // party and guild
    std::uint64_t duplicate_window_ms = 30'000;
    bool moderation_log = true;
    std::int64_t retention_days = 30;
    std::uint64_t purge_interval_ms = 3'600'000;

    static ChatSettings from_config(const Config& config);
};

enum class ChannelScope : std::uint8_t { zone, capitals, faction };

struct ChannelTemplate {
    std::uint32_t id = 0;
    std::string code;  // general, trade, defense, lfg
    std::string name;
    ChannelScope scope = ChannelScope::faction;
    bool players_can_write = true;
};

// Per-character chat state (in memory: lives while the character is online).
struct ChatState : Component {
    RateWindow local, global, whisper, group;
    DuplicateGuard duplicates;
    ObjectGuid reply_to;          // last character that whispered us (R11)
    std::string reply_name;
    std::set<std::uint32_t> left_channels;  // fixed channels the player left
};

struct ChatContent {
    ChatFilter filter;
    LanguageTable language;
    std::vector<ChannelTemplate> channels;
    std::string emote_garbled_text;  // "hace gestos extraños."
};

class Chat final : public IChat {
public:
    Chat(World& world, ChatSettings settings, ChatContent content, std::uint64_t first_message_id);

    // --- IChat ---
    void send_system(Player& player, std::string_view text) override;
    void broadcast_system(std::string_view text, Faction faction = Faction::none) override;
    bool is_muted(const Player& player) const override;
    void send_defense(std::uint32_t zone_id, Faction faction, std::string_view text) override;
    void creature_say(const Creature& creature, std::string_view name, std::string_view text, bool yell) override;

    // --- opcodes and events ---
    void handle_message(Session& session, Packet& packet);
    void handle_join_channel(Session& session, Packet& packet);
    void handle_leave_channel(Session& session, Packet& packet);
    void on_entered_world(const PlayerEnteredWorld& event);
    void on_zone_changed(const ZoneChanged& event);
    void update(std::chrono::milliseconds elapsed);

    // R41: deletes old rows of the moderation log (also run by update()).
    void purge_moderation_log();
    std::uint64_t next_message_id() const { return next_message_id_; }

private:
    struct Route {
        std::vector<Player*> recipients;
        Player* whisper_target = nullptr;
        std::uint32_t channel_id = 0;
        std::uint32_t zone_id = 0;
        bool other_faction_garbled = false;  // say, yell, emote (R7)
    };
    struct RouteFailure {
        std::optional<ChatRestriction> restriction;
        std::optional<ChatChannelNotify> notify;
        bool player_not_available = false;
    };

    std::optional<RouteFailure> route(Player& sender, ChatMsgType type, const std::string& target_name,
                                      std::uint32_t channel_id, Route& out);
    std::optional<RouteFailure> route_whisper(Player& sender, const std::string& target_name, Route& out);
    std::optional<RouteFailure> route_channel(Player& sender, std::uint32_t channel_id, Route& out);
    void deliver(Player& sender, ChatMsgType type, const Route& route, const std::string& original,
                 const FilterOutcome& filtered, std::chrono::steady_clock::time_point started);
    void write_moderation_log(const Player& sender, ChatMsgType type, const Route& route, const std::string& original,
                              const FilterOutcome& filtered, std::size_t recipients);

    void reject(Player& player, ChatMsgType type, ChatRestriction reason, std::uint32_t seconds_left = 0);
    void send_not_available(Player& player, const std::string& target_name);
    void send_channel_notify(Player& player, ChatChannelNotify notify, std::uint32_t channel_id, std::uint32_t zone_id);
    void send_server_message(const Player& player, ServerMessageKind kind, std::string_view text);

    const ChannelTemplate* find_channel(std::uint32_t id) const;
    const ChannelTemplate* find_channel(std::string_view code) const;
    std::uint32_t zone_of(const Player& player) const;  // 0 = unknown (no IZones)
    bool in_own_capital(const Player& player) const;
    bool ignores(const Player& receiver, const Player& sender) const;
    RateWindow& window_for(ChatState& state, ChatMsgType type);
    const RateRule& rule_for(ChatMsgType type) const;

    World& world_;
    ChatSettings settings_;
    ChatContent content_;
    std::uint64_t next_message_id_;
    std::uint64_t purge_elapsed_ms_ = 0;
};

const char* chat_type_name(ChatMsgType type);

}  // namespace tf::s14
