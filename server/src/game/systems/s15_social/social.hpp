// System 15 · Social, grupos y hermandades (docs/sistemas/15-social-grupos-y-hermandades.md).
//
// One class, Social, owns the three parts and implements ISocial:
//   contacts.cpp  friends and ignored (per character, CharacterPart)
//   groups.cpp    groups of up to 5 (tables social_group*, loaded at startup)
//   guilds.cpp    guilds with ranks and rights (tables guild*, loaded at startup)
//   social.cpp    settings, ISocial, login/logout, loading and helpers
//
// Everything runs on the world thread. Writes to the characters database go
// through world.characters_db().post with copies of the data.
#pragma once

#include "common/config.hpp"
#include "common/opcodes.hpp"
#include "common/packet.hpp"
#include "game/core/character_store.hpp"
#include "game/core/contracts/s15_social.hpp"
#include "game/core/entity.hpp"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace tf {
class World;
class Session;
namespace db { class Database; }
}  // namespace tf

namespace tf::s15 {

struct SocialSettings {
    std::uint32_t max_friends = 50;
    std::uint32_t max_ignores = 50;
    std::uint32_t friend_adds_per_minute = 10;
    std::uint32_t group_max_members = 5;
    std::uint64_t group_invite_ms = 60'000;
    std::uint32_t group_invites_per_minute = 10;
    std::uint64_t leader_offline_ms = 300'000;
    std::uint8_t guild_create_level = 10;
    std::uint64_t guild_create_cost = 1000;  // copper
    std::uint32_t guild_max_members = 250;
    std::uint64_t guild_invite_ms = 60'000;
    std::uint32_t guild_invites_per_minute = 10;
    std::int64_t guild_join_cooldown_s = 86'400;
    std::uint64_t roster_interval_ms = 5'000;

    static SocialSettings from(const Config& config);
};

// Rank rights (bit numbers of the spec's table; our own values).
enum class GuildRight : std::uint32_t {
    chat_listen = 1u << 0,
    chat_speak = 1u << 1,
    officer_listen = 1u << 2,
    officer_speak = 1u << 3,
    invite = 1u << 4,
    remove = 1u << 5,
    promote = 1u << 6,
    demote = 1u << 7,
    set_motd = 1u << 8,
    edit_public_note = 1u << 9,
    view_officer_note = 1u << 10,
    edit_officer_note = 1u << 11,
    edit_info = 1u << 12,
    manage_ranks = 1u << 13,
};
constexpr std::uint32_t kAllGuildRights = (1u << 14) - 1;
constexpr std::size_t kMinGuildRanks = 2;
constexpr std::size_t kMaxGuildRanks = 10;
constexpr std::size_t kMaxNoteLength = 48;      // friend note (R8)
constexpr std::size_t kMaxMotdLength = 128;     // R38
constexpr std::size_t kMaxRankNameLength = 20;  // guild_rank.name
constexpr std::uint8_t kMinLootThreshold = 2;   // uncommon (12, R17)
constexpr std::uint8_t kMaxLootThreshold = 4;   // epic

// "chat_listen" -> bit; nullopt if unknown. "all" is handled by the caller.
std::optional<std::uint32_t> guild_right_from_name(const std::string& name);

// Counts actions inside a sliding window (invites per minute...).
struct RateWindow {
    std::deque<std::uint64_t> times_ms;
    bool allow(std::uint64_t now_ms, std::uint32_t limit, std::uint64_t window_ms);
};

// --- Per character (component) ----------------------------------------------

struct Contact {
    std::string name;
    bool is_friend = false;
    bool ignored = false;
    std::string note;
    // Does the other have me as friend? Read from the database at load and
    // kept up to date when the other leaves the world; while the other is
    // online, its own SocialState is the truth.
    bool reverse_friend = false;
};

struct SocialState : Component {
    std::map<ObjectGuid, Contact> contacts;  // ordered: stable lists
    bool appear_offline = false;
    // Runtime only.
    RateWindow friend_adds;
    RateWindow group_invites;
    RateWindow guild_invites;
    std::uint64_t last_roster_ms = 0;
    bool roster_sent = false;
};

// True if `state` (may be null) has `guid` as friend.
bool lists_as_friend(const SocialState* state, ObjectGuid guid);

// --- Groups -------------------------------------------------------------------

struct GroupMember {
    ObjectGuid guid;
    std::string name;
    std::uint8_t level = 1;
    std::uint8_t class_id = 0;
    std::uint64_t join_order = 0;      // seniority (R17)
    std::int64_t joined_at = 0;        // unix seconds
    std::uint64_t offline_since_ms = 0;  // world clock; meaningful while offline
};

struct Group {
    std::uint32_t id = 0;
    ObjectGuid leader;
    LootMethod loot_method = LootMethod::LOOT_NEED_GREED;  // like in WoW
    std::uint8_t loot_threshold = 2;
    ObjectGuid master_looter;
    std::int64_t created_at = 0;
    std::vector<GroupMember> members;  // in join order

    GroupMember* member(ObjectGuid guid);
};

struct PendingInvite {
    ObjectGuid inviter;
    std::uint32_t guild_id = 0;  // guild invites only
    std::uint64_t expires_ms = 0;
};

// --- Guilds -------------------------------------------------------------------

struct GuildRank {
    std::uint8_t id = 0;
    std::string name;
    std::uint32_t rights = 0;
};

struct GuildMember {
    ObjectGuid guid;
    std::string name;
    std::uint8_t rank = 0;
    std::uint8_t level = 1;
    std::uint8_t class_id = 0;
    std::int64_t joined_at = 0;
    std::int64_t last_seen_at = 0;  // unix seconds (for the roster)
};

struct Guild {
    std::uint32_t id = 0;
    std::string name;
    std::string name_key;
    Faction faction = Faction::none;
    ObjectGuid leader;
    std::string motd;
    std::int64_t created_at = 0;
    std::vector<GuildRank> ranks;               // index = rank id
    std::map<ObjectGuid, GuildMember> members;  // ordered: stable roster
};

// A character found by name, online or in the database.
struct CharacterRef {
    bool found = false;
    ObjectGuid guid;
    std::uint32_t account_id = 0;
    Faction faction = Faction::none;
    std::string name;
    std::uint8_t level = 1;
    std::uint8_t class_id = 0;
    bool has_me_as_friend = false;  // only filled for friend additions
};

class Social final : public ISocial {
public:
    Social(World& world, SocialSettings settings, std::vector<GuildRank> default_ranks);

    // install(): opcodes, events, CharacterPart.
    void register_handlers();
    void subscribe_events();
    CharacterPart character_part();
    // Groups, guilds and cooldowns from the characters database (startup).
    void load(db::Database& db);
    void update();

    // Tests: unix clock for the persistent timestamps (guild cooldown).
    void set_clock_for_tests(std::function<std::int64_t()> clock) { clock_ = std::move(clock); }

    // --- ISocial ---
    std::uint32_t group_id(const Player& player) const override;
    std::vector<ObjectGuid> group_members(std::uint32_t group_id) const override;
    std::uint32_t guild_id(const Player& player) const override;
    // 14 (chat) delivers guild chat to the online ones.
    std::vector<ObjectGuid> guild_members(std::uint32_t guild_id) const override {
        std::vector<ObjectGuid> out;
        if (const Guild* guild = find_guild(guild_id)) {
            for (const auto& [guid, member] : guild->members) out.push_back(guid);
        }
        return out;
    }
    bool is_ignoring(const Player& who, const Player& sender) const override;
    bool are_friends(const Player& a, const Player& b) const override;
    ObjectGuid group_leader(std::uint32_t group_id) const override;
    std::uint8_t group_loot_method(std::uint32_t group_id) const override;
    std::uint8_t group_loot_threshold(std::uint32_t group_id) const override;
    ObjectGuid group_master_looter(std::uint32_t group_id) const override;
    std::uint32_t guild_rights(const Player& player) const override;
    bool appears_offline(const Player& player) const override;

    // Read-only views for tests and other files of this system.
    const Group* find_group(std::uint32_t id) const;
    const Guild* find_guild(std::uint32_t id) const;
    std::size_t group_count() const { return groups_.size(); }
    std::size_t guild_count() const { return guilds_.size(); }

private:
    // --- social.cpp ---
    void on_entered_world(Player& player, bool same_body);
    void on_leaving_world(Player& player);
    void send_result(const Player& player, SocialCommand command, SocialResult result, const std::string& name = {});
    // Finds a character by name: online now, or in the database (callback on
    // the world thread, maybe on a later tick). `about` fills has_me_as_friend.
    void find_character(const std::string& name, ObjectGuid about, std::function<void(const CharacterRef&)> done);
    std::uint32_t zone_of(const Player& player) const;
    std::int64_t unix_now() const;
    static const char* result_name(SocialResult result);

    // --- contacts.cpp ---
    void handle_add_friend(Player& player, Packet& packet);
    void handle_del_friend(Player& player, Packet& packet);
    void handle_add_ignore(Player& player, Packet& packet);
    void handle_del_ignore(Player& player, Packet& packet);
    void handle_appear_offline(Player& player, Packet& packet);
    void send_appear_offline(const Player& player, bool enabled);
    void finish_add_friend(ObjectGuid owner, const std::string& note, const CharacterRef& target);
    void finish_add_ignore(ObjectGuid owner, const CharacterRef& target);
    bool is_mutual(const Player& owner, ObjectGuid other) const;
    bool visible_online(ObjectGuid guid) const;
    void send_friend_list(Player& player);
    void send_friend_status(const Player& to, FriendStatus status, ObjectGuid other, const std::string& name);
    void notify_friends_presence(Player& player, bool online);
    void persist_contact(ObjectGuid owner, ObjectGuid other, const Contact* contact);
    void persist_appear_offline(ObjectGuid owner, bool enabled);
    void log_contact(const char* action, SocialResult result, bool mutual);

    // --- groups.cpp ---
    void handle_group_invite(Player& player, Packet& packet);
    void handle_group_accept(Player& player);
    void handle_group_decline(Player& player);
    void handle_group_uninvite(Player& player, Packet& packet);
    void handle_group_leave(Player& player);
    void handle_group_set_leader(Player& player, Packet& packet);
    void handle_group_set_loot(Player& player, Packet& packet);
    Group* group_of(ObjectGuid guid);
    const Group* group_of(ObjectGuid guid) const;
    GroupMember make_group_member(const Player& player);
    void remove_from_group(Group& group, ObjectGuid guid, const char* action);
    void disband_group(Group& group);
    void promote_senior_leader(Group& group);
    // `going_offline` is shown offline (the player is leaving the world right now).
    void send_group_list(const Group& group, ObjectGuid going_offline = {});
    void send_empty_group_list(ObjectGuid guid);
    void group_changed(const Group& group, const char* action);
    void persist_group(const Group& group);
    void delete_group_rows(std::uint32_t group_id);
    void update_groups();

    // --- guilds.cpp ---
    void handle_guild_create(Player& player, Packet& packet);
    void handle_guild_invite(Player& player, Packet& packet);
    void handle_guild_accept(Player& player);
    void handle_guild_decline(Player& player);
    void handle_guild_roster(Player& player);
    void handle_guild_leave(Player& player);
    void handle_guild_remove(Player& player, Packet& packet);
    void handle_guild_motd(Player& player, Packet& packet);
    void handle_guild_ranks(Player& player, Packet& packet);
    void handle_guild_promote(Player& player, Packet& packet, bool promote);
    void handle_guild_set_leader(Player& player, Packet& packet);
    Guild* guild_of(ObjectGuid guid);
    const Guild* guild_of(ObjectGuid guid) const;
    // The acting member if they belong to a guild and have `right` (0 = none needed);
    // otherwise answers the error and returns nullptr.
    GuildMember* guild_actor(Player& player, SocialCommand command, const char* action, std::uint32_t needed, Guild*& guild);
    void guild_result(const Player& player, SocialCommand command, const char* action, SocialResult result,
                      const Guild* guild, const std::string& name = {});
    void add_guild_member(Guild& guild, const Player& player, std::uint8_t rank);
    void remove_guild_member(Guild& guild, ObjectGuid guid, GuildEvent event, const std::string& actor_name);
    void disband_guild(Guild& guild);
    void broadcast_guild_event(const Guild& guild, GuildEvent event, const std::string& name,
                               const std::string& target_name, std::uint8_t rank);
    void send_roster(Player& player, const Guild& guild);
    void persist_guild(const Guild& guild);  // header + ranks
    void persist_guild_member(const Guild& guild, const GuildMember& member);
    void delete_guild_member_row(ObjectGuid guid);
    void persist_cooldown(ObjectGuid guid, std::int64_t can_join_at);
    void update_guild_invites();

    World& world_;
    SocialSettings settings_;
    std::vector<GuildRank> default_ranks_;
    std::function<std::int64_t()> clock_;

    std::map<std::uint32_t, Group> groups_;
    std::unordered_map<ObjectGuid, std::uint32_t, ObjectGuidHash> group_by_member_;
    std::unordered_map<ObjectGuid, PendingInvite, ObjectGuidHash> group_invites_;  // by invitee
    std::uint32_t next_group_id_ = 1;
    std::uint64_t next_join_order_ = 1;
    std::uint64_t last_group_check_ms_ = 0;

    std::map<std::uint32_t, Guild> guilds_;
    std::unordered_map<ObjectGuid, std::uint32_t, ObjectGuidHash> guild_by_member_;
    std::unordered_map<ObjectGuid, PendingInvite, ObjectGuidHash> guild_invites_;  // by invitee
    std::unordered_map<ObjectGuid, std::int64_t, ObjectGuidHash> guild_cooldowns_;  // can_join_at
    std::uint32_t next_guild_id_ = 1;
};

// Loads server/data/s15_social/guild_ranks.json. Empty + error on failure.
std::vector<GuildRank> parse_default_ranks(const nlohmann::json& data, std::string& error);

}  // namespace tf::s15
