// Shared part of system 15: settings, ISocial, login and logout, finding
// characters by name, the CharacterPart of the contacts and the startup load.
#include "game/systems/s15_social/social.hpp"

#include "common/db/database.hpp"
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s17_zones.hpp"
#include "game/core/game_events.hpp"
#include "game/world.hpp"

#include <algorithm>

namespace tf::s15 {

// ------------------------------------------------------------ settings ---

SocialSettings SocialSettings::from(const Config& config) {
    auto u32 = [&](const char* key, std::int64_t fallback) {
        return static_cast<std::uint32_t>(std::max<std::int64_t>(0, config.get_int(key, fallback)));
    };
    auto ms = [&](const char* key, std::int64_t fallback_s) {
        return static_cast<std::uint64_t>(std::max<std::int64_t>(0, config.get_int(key, fallback_s))) * 1000u;
    };
    SocialSettings s;
    s.max_friends = u32("Social.MaxFriends", 50);
    s.max_ignores = u32("Social.MaxIgnores", 50);
    s.friend_adds_per_minute = u32("Social.FriendAddsPerMinute", 10);
    s.group_max_members = std::max<std::uint32_t>(2, u32("Social.Group.MaxMembers", 5));
    s.group_invite_ms = ms("Social.Group.InviteSeconds", 60);
    s.group_invites_per_minute = u32("Social.Group.InvitesPerMinute", 10);
    s.leader_offline_ms = ms("Social.Group.LeaderOfflineSeconds", 300);
    s.guild_create_level = static_cast<std::uint8_t>(std::min<std::uint32_t>(255, u32("Social.Guild.CreateLevel", 10)));
    s.guild_create_cost = static_cast<std::uint64_t>(std::max<std::int64_t>(0, config.get_int("Social.Guild.CreateCost", 1000)));
    s.guild_max_members = u32("Social.Guild.MaxMembers", 250);
    s.guild_invite_ms = ms("Social.Guild.InviteSeconds", 60);
    s.guild_invites_per_minute = u32("Social.Guild.InvitesPerMinute", 10);
    s.guild_join_cooldown_s = std::max<std::int64_t>(0, config.get_int("Social.Guild.JoinCooldownSeconds", 86'400));
    s.roster_interval_ms = ms("Social.Guild.RosterIntervalSeconds", 5);
    return s;
}

std::optional<std::uint32_t> guild_right_from_name(const std::string& name) {
    static const std::map<std::string, GuildRight> names = {
        {"chat_listen", GuildRight::chat_listen},       {"chat_speak", GuildRight::chat_speak},
        {"officer_listen", GuildRight::officer_listen}, {"officer_speak", GuildRight::officer_speak},
        {"invite", GuildRight::invite},                 {"remove", GuildRight::remove},
        {"promote", GuildRight::promote},               {"demote", GuildRight::demote},
        {"set_motd", GuildRight::set_motd},             {"edit_public_note", GuildRight::edit_public_note},
        {"view_officer_note", GuildRight::view_officer_note}, {"edit_officer_note", GuildRight::edit_officer_note},
        {"edit_info", GuildRight::edit_info},           {"manage_ranks", GuildRight::manage_ranks},
    };
    auto it = names.find(name);
    if (it == names.end()) return std::nullopt;
    return static_cast<std::uint32_t>(it->second);
}

std::vector<GuildRank> parse_default_ranks(const nlohmann::json& data, std::string& error) {
    std::vector<GuildRank> ranks;
    if (!data.contains("ranks") || !data["ranks"].is_array()) {
        error = "guild_ranks.json: missing \"ranks\" array";
        return {};
    }
    for (const auto& entry : data["ranks"]) {
        GuildRank rank;
        rank.id = static_cast<std::uint8_t>(ranks.size());
        rank.name = entry.value("name", std::string());
        if (rank.name.empty()) {
            error = "guild_ranks.json: rank " + std::to_string(rank.id) + " without name";
            return {};
        }
        for (const auto& right : entry.value("rights", nlohmann::json::array())) {
            const std::string right_name = right.is_string() ? right.get<std::string>() : std::string();
            if (right_name == "all") {
                rank.rights = kAllGuildRights;
            } else if (auto bit = guild_right_from_name(right_name)) {
                rank.rights |= *bit;
            } else {
                error = "guild_ranks.json: unknown right " + right_name;
                return {};
            }
        }
        ranks.push_back(std::move(rank));
    }
    if (ranks.size() < kMinGuildRanks || ranks.size() > kMaxGuildRanks || ranks[0].rights != kAllGuildRights) {
        error = "guild_ranks.json: 2 to 10 ranks, and the first one (guild master) with \"all\"";
        return {};
    }
    return ranks;
}

bool lists_as_friend(const SocialState* state, ObjectGuid guid) {
    if (!state) return false;
    auto it = state->contacts.find(guid);
    return it != state->contacts.end() && it->second.is_friend;
}

bool RateWindow::allow(std::uint64_t now_ms, std::uint32_t limit, std::uint64_t window_ms) {
    while (!times_ms.empty() && times_ms.front() + window_ms <= now_ms) times_ms.pop_front();
    if (times_ms.size() >= limit) return false;
    times_ms.push_back(now_ms);
    return true;
}

GroupMember* Group::member(ObjectGuid guid) {
    auto it = std::find_if(members.begin(), members.end(), [&](const GroupMember& m) { return m.guid == guid; });
    return it == members.end() ? nullptr : &*it;
}

// ---------------------------------------------------------- lifecycle ---

Social::Social(World& world, SocialSettings settings, std::vector<GuildRank> default_ranks)
    : world_(world), settings_(settings), default_ranks_(std::move(default_ranks)) {}

void Social::register_handlers() {
    auto on = [this](Opcode opcode, std::function<void(Player&, Packet&)> handler) {
        world_.opcodes().add(opcode, SessionState::in_world, [this, handler](Session& session, Packet& packet) {
            if (Player* player = world_.player_of(session)) handler(*player, packet);
        });
    };
    on(Opcode::CMSG_ADD_FRIEND, [this](Player& p, Packet& k) { handle_add_friend(p, k); });
    on(Opcode::CMSG_DEL_FRIEND, [this](Player& p, Packet& k) { handle_del_friend(p, k); });
    on(Opcode::CMSG_ADD_IGNORE, [this](Player& p, Packet& k) { handle_add_ignore(p, k); });
    on(Opcode::CMSG_DEL_IGNORE, [this](Player& p, Packet& k) { handle_del_ignore(p, k); });
    on(Opcode::CMSG_SET_APPEAR_OFFLINE, [this](Player& p, Packet& k) { handle_appear_offline(p, k); });

    on(Opcode::CMSG_GROUP_INVITE, [this](Player& p, Packet& k) { handle_group_invite(p, k); });
    on(Opcode::CMSG_GROUP_ACCEPT, [this](Player& p, Packet&) { handle_group_accept(p); });
    on(Opcode::CMSG_GROUP_DECLINE, [this](Player& p, Packet&) { handle_group_decline(p); });
    on(Opcode::CMSG_GROUP_UNINVITE, [this](Player& p, Packet& k) { handle_group_uninvite(p, k); });
    on(Opcode::CMSG_GROUP_LEAVE, [this](Player& p, Packet&) { handle_group_leave(p); });
    on(Opcode::CMSG_GROUP_SET_LEADER, [this](Player& p, Packet& k) { handle_group_set_leader(p, k); });
    on(Opcode::CMSG_GROUP_SET_LOOT, [this](Player& p, Packet& k) { handle_group_set_loot(p, k); });

    on(Opcode::CMSG_GUILD_CREATE, [this](Player& p, Packet& k) { handle_guild_create(p, k); });
    on(Opcode::CMSG_GUILD_INVITE, [this](Player& p, Packet& k) { handle_guild_invite(p, k); });
    on(Opcode::CMSG_GUILD_ACCEPT, [this](Player& p, Packet&) { handle_guild_accept(p); });
    on(Opcode::CMSG_GUILD_DECLINE, [this](Player& p, Packet&) { handle_guild_decline(p); });
    on(Opcode::CMSG_GUILD_ROSTER, [this](Player& p, Packet&) { handle_guild_roster(p); });
    on(Opcode::CMSG_GUILD_LEAVE, [this](Player& p, Packet&) { handle_guild_leave(p); });
    on(Opcode::CMSG_GUILD_REMOVE, [this](Player& p, Packet& k) { handle_guild_remove(p, k); });
    on(Opcode::CMSG_GUILD_MOTD, [this](Player& p, Packet& k) { handle_guild_motd(p, k); });
    on(Opcode::CMSG_GUILD_RANKS, [this](Player& p, Packet& k) { handle_guild_ranks(p, k); });
    on(Opcode::CMSG_GUILD_PROMOTE, [this](Player& p, Packet& k) { handle_guild_promote(p, k, true); });
    on(Opcode::CMSG_GUILD_DEMOTE, [this](Player& p, Packet& k) { handle_guild_promote(p, k, false); });
    on(Opcode::CMSG_GUILD_SET_LEADER, [this](Player& p, Packet& k) { handle_guild_set_leader(p, k); });
}

void Social::subscribe_events() {
    world_.events().subscribe<PlayerEnteredWorld>([this](const PlayerEnteredWorld& e) {
        if (Player* player = world_.find_player(e.player)) on_entered_world(*player, e.same_body);
    });
    world_.events().subscribe<PlayerLeavingWorld>([this](const PlayerLeavingWorld& e) {
        if (Player* player = world_.find_player(e.player)) on_leaving_world(*player);
    });
    world_.events().subscribe<LevelUp>([this](const LevelUp& e) {
        if (Group* group = group_of(e.player)) {
            if (GroupMember* member = group->member(e.player)) member->level = e.new_level;
        }
        if (Guild* guild = guild_of(e.player)) {
            if (auto it = guild->members.find(e.player); it != guild->members.end()) it->second.level = e.new_level;
        }
    });
}

void Social::update() {
    const auto now = world_.now_ms();
    std::erase_if(group_invites_, [now](const auto& entry) { return entry.second.expires_ms <= now; });
    update_guild_invites();
    if (now - last_group_check_ms_ >= 1000) {  // R17 does not need more than once per second
        last_group_check_ms_ = now;
        update_groups();
    }
}

void Social::on_entered_world(Player& player, bool same_body) {
    auto& state = player.get_or_add<SocialState>();
    // Keep the reverse view of the contacts that are online now.
    for (auto& [other_guid, contact] : state.contacts) {
        if (const Player* other = world_.find_player(other_guid)) {
            contact.reverse_friend = lists_as_friend(other->get<SocialState>(), player.guid());
            contact.name = other->name;
        }
    }
    send_friend_list(player);
    send_appear_offline(player, state.appear_offline);
    if (!same_body) notify_friends_presence(player, true);  // for the others it never left

    if (Group* group = group_of(player.guid())) {
        if (GroupMember* member = group->member(player.guid())) {
            member->name = player.name;
            member->level = player.level;
            member->class_id = player.class_id;
        }
        send_group_list(*group);
    }
    if (Guild* guild = guild_of(player.guid())) {
        auto& member = guild->members[player.guid()];
        member.name = player.name;
        member.level = player.level;
        member.class_id = player.class_id;
        member.last_seen_at = unix_now();
        if (!same_body) broadcast_guild_event(*guild, GuildEvent::GUILD_EVENT_ONLINE, player.name, {}, member.rank);
    }
}

void Social::on_leaving_world(Player& player) {
    const auto guid = player.guid();
    const auto* state = player.get<SocialState>();
    notify_friends_presence(player, false);
    // Everyone online who has this player in a list remembers whether the
    // friendship is mutual, for while this player is offline.
    world_.for_each_player([&](Player& other) {
        if (other.guid() == guid) return;
        auto* other_state = other.get<SocialState>();
        if (!other_state) return;
        auto it = other_state->contacts.find(guid);
        if (it == other_state->contacts.end()) return;
        it->second.reverse_friend = lists_as_friend(state, other.guid());
    });
    group_invites_.erase(guid);
    guild_invites_.erase(guid);

    if (Group* group = group_of(guid)) {
        if (GroupMember* member = group->member(guid)) member->offline_since_ms = world_.now_ms();
        send_group_list(*group, guid);  // still in the world for a moment: shown offline already
    }
    if (Guild* guild = guild_of(guid)) {
        auto& member = guild->members[guid];
        member.last_seen_at = unix_now();
        broadcast_guild_event(*guild, GuildEvent::GUILD_EVENT_OFFLINE, player.name, {}, member.rank);
    }
}

// -------------------------------------------------------------- ISocial ---

std::uint32_t Social::group_id(const Player& player) const {
    auto it = group_by_member_.find(player.guid());
    return it == group_by_member_.end() ? 0 : it->second;
}

std::vector<ObjectGuid> Social::group_members(std::uint32_t id) const {
    std::vector<ObjectGuid> out;
    if (const Group* group = find_group(id)) {
        for (const auto& member : group->members) out.push_back(member.guid);
    }
    return out;
}

std::uint32_t Social::guild_id(const Player& player) const {
    auto it = guild_by_member_.find(player.guid());
    return it == guild_by_member_.end() ? 0 : it->second;
}

bool Social::is_ignoring(const Player& who, const Player& sender) const {
    const auto* state = who.get<SocialState>();
    if (!state) return false;
    auto it = state->contacts.find(sender.guid());
    return it != state->contacts.end() && it->second.ignored;
}

bool Social::are_friends(const Player& a, const Player& b) const { return is_mutual(a, b.guid()); }

ObjectGuid Social::group_leader(std::uint32_t id) const {
    const Group* group = find_group(id);
    return group ? group->leader : ObjectGuid{};
}

std::uint8_t Social::group_loot_method(std::uint32_t id) const {
    const Group* group = find_group(id);
    return group ? static_cast<std::uint8_t>(group->loot_method) : 0;
}

std::uint8_t Social::group_loot_threshold(std::uint32_t id) const {
    const Group* group = find_group(id);
    return group ? group->loot_threshold : 0;
}

ObjectGuid Social::group_master_looter(std::uint32_t id) const {
    const Group* group = find_group(id);
    return group && group->loot_method == LootMethod::LOOT_MASTER ? group->master_looter : ObjectGuid{};
}

std::uint32_t Social::guild_rights(const Player& player) const {
    const Guild* guild = guild_of(player.guid());
    if (!guild) return 0;
    const auto& member = guild->members.at(player.guid());
    return member.rank < guild->ranks.size() ? guild->ranks[member.rank].rights : 0;
}

bool Social::appears_offline(const Player& player) const {
    const auto* state = player.get<SocialState>();
    return state && state->appear_offline;
}

const Group* Social::find_group(std::uint32_t id) const {
    auto it = groups_.find(id);
    return it == groups_.end() ? nullptr : &it->second;
}

const Guild* Social::find_guild(std::uint32_t id) const {
    auto it = guilds_.find(id);
    return it == guilds_.end() ? nullptr : &it->second;
}

// -------------------------------------------------------------- helpers ---

void Social::send_result(const Player& player, SocialCommand command, SocialResult result, const std::string& name) {
    ByteBuffer b;
    b.write_u8(static_cast<std::uint8_t>(command));
    b.write_u8(static_cast<std::uint8_t>(result));
    b.write_string(name);
    world_.send_to(player, {Opcode::SMSG_SOCIAL_RESULT, std::move(b)});
}

void Social::find_character(const std::string& name, ObjectGuid about, std::function<void(const CharacterRef&)> done) {
    if (Player* online = world_.find_player_by_name(name)) {
        CharacterRef ref{true, online->guid(), online->account_id, online->faction, online->name, online->level, online->class_id};
        if (const auto* state = online->get<SocialState>()) {
            auto it = state->contacts.find(about);
            ref.has_me_as_friend = it != state->contacts.end() && it->second.is_friend;
        }
        done(ref);
        return;
    }
    // Offline: the characters table (02 adds faction and state).
    auto ref = std::make_shared<CharacterRef>();
    world_.characters_db().post(
        [ref, name, about](db::Database& db) {
            auto stmt = db.prepare(
                "SELECT c.guid, c.account_id, c.faction, c.name, c.level, c.class_id,"
                " EXISTS(SELECT 1 FROM character_social s WHERE s.character_guid = c.guid"
                "        AND s.other_character_guid = ?2 AND (s.flags & 1) != 0)"
                " FROM characters c WHERE c.name = ?1 AND c.state = 1 AND c.deleted_at IS NULL");
            stmt.bind(1, name).bind(2, static_cast<std::int64_t>(about.counter()));
            if (!stmt.step()) return;
            ref->found = true;
            ref->guid = ObjectGuid::make(GuidType::player, static_cast<std::uint64_t>(stmt.column_int(0)));
            ref->account_id = static_cast<std::uint32_t>(stmt.column_int(1));
            ref->faction = static_cast<Faction>(stmt.column_int(2));
            ref->name = stmt.column_text(3);
            ref->level = static_cast<std::uint8_t>(stmt.column_int(4));
            ref->class_id = static_cast<std::uint8_t>(stmt.column_int(5));
            ref->has_me_as_friend = stmt.column_int(6) != 0;
        },
        [ref, done = std::move(done)] { done(*ref); });
}

std::uint32_t Social::zone_of(const Player& player) const {
    const auto* zones = world_.services().get<IZones>();
    const ZoneInfo* zone = zones ? zones->zone_at(player.position) : nullptr;
    return zone ? zone->zone_id : 0;
}

std::int64_t Social::unix_now() const { return clock_ ? clock_() : db::unix_now(); }

const char* Social::result_name(SocialResult result) {
    switch (result) {
        case SocialResult::SOCIAL_OK: return "ok";
        case SocialResult::SOCIAL_NOT_FOUND: return "not_found";
        case SocialResult::SOCIAL_SELF: return "self";
        case SocialResult::SOCIAL_LIST_FULL: return "list_full";
        case SocialResult::SOCIAL_ALREADY: return "already";
        case SocialResult::SOCIAL_NOT_IN_LIST: return "not_in_list";
        case SocialResult::SOCIAL_NOT_AVAILABLE: return "not_available";
        case SocialResult::SOCIAL_ALREADY_IN_GROUP: return "already_in_group";
        case SocialResult::SOCIAL_GROUP_FULL: return "group_full";
        case SocialResult::SOCIAL_NOT_LEADER: return "not_leader";
        case SocialResult::SOCIAL_INVITE_PENDING: return "invite_pending";
        case SocialResult::SOCIAL_NO_INVITE: return "no_invite";
        case SocialResult::SOCIAL_THROTTLED: return "throttled";
        case SocialResult::SOCIAL_NOT_IN_GROUP: return "not_in_group";
        case SocialResult::SOCIAL_NO_PERMISSION: return "no_permission";
        case SocialResult::SOCIAL_ALREADY_IN_GUILD: return "already_in_guild";
        case SocialResult::SOCIAL_GUILD_FULL: return "guild_full";
        case SocialResult::SOCIAL_RANK_TOO_HIGH: return "rank_too_high";
        case SocialResult::SOCIAL_NAME_INVALID: return "name_invalid";
        case SocialResult::SOCIAL_NAME_TAKEN: return "name_taken";
        case SocialResult::SOCIAL_COOLDOWN: return "cooldown";
        case SocialResult::SOCIAL_NOT_IN_GUILD: return "not_in_guild";
        case SocialResult::SOCIAL_NOT_ENOUGH_MONEY: return "not_enough_money";
        case SocialResult::SOCIAL_LEVEL_TOO_LOW: return "level_too_low";
        case SocialResult::SOCIAL_INVALID: return "invalid";
        case SocialResult::SOCIAL_IS_GUILD_MASTER: return "is_guild_master";
    }
    return "unknown";
}

// ------------------------------------------------------- CharacterPart ---

CharacterPart Social::character_part() {
    CharacterPart part;
    part.name = "s15_social";
    part.load = [](db::Database& db, ObjectGuid guid) -> CharacterPart::Apply {
        auto state = std::make_shared<SocialState>();
        const auto id = static_cast<std::int64_t>(guid.counter());
        auto stmt = db.prepare(
            "SELECT s.other_character_guid, s.flags, s.note, c.name,"
            " EXISTS(SELECT 1 FROM character_social r WHERE r.character_guid = s.other_character_guid"
            "        AND r.other_character_guid = s.character_guid AND (r.flags & 1) != 0)"
            " FROM character_social s JOIN characters c ON c.guid = s.other_character_guid"
            " WHERE s.character_guid = ?1 AND c.state = 1 AND c.deleted_at IS NULL");
        stmt.bind(1, id);
        while (stmt.step()) {
            Contact contact;
            const auto flags = stmt.column_int(1);
            contact.is_friend = (flags & 1) != 0;
            contact.ignored = (flags & 2) != 0;
            contact.note = stmt.column_text(2);
            contact.name = stmt.column_text(3);
            contact.reverse_friend = stmt.column_int(4) != 0;
            state->contacts[ObjectGuid::make(GuidType::player, static_cast<std::uint64_t>(stmt.column_int(0)))] = contact;
        }
        auto settings = db.prepare("SELECT appear_offline FROM character_social_settings WHERE character_guid = ?1");
        settings.bind(1, id);
        if (settings.step()) state->appear_offline = settings.column_int(0) != 0;
        return [state](Player& player) {
            auto& target = player.get_or_add<SocialState>();
            target.contacts = state->contacts;
            target.appear_offline = state->appear_offline;
        };
    };
    part.snapshot = [](const Player& player) -> CharacterPart::Write {
        const auto* state = player.get<SocialState>();
        if (!state) return {};
        auto contacts = state->contacts;
        const bool appear_offline = state->appear_offline;
        const auto id = static_cast<std::int64_t>(player.guid().counter());
        return [contacts = std::move(contacts), appear_offline, id](db::Database& db) {
            db.prepare("DELETE FROM character_social WHERE character_guid = ?1").bind(1, id).run();
            auto insert = db.prepare(
                "INSERT INTO character_social (character_guid, other_character_guid, flags, note, created_at)"
                " VALUES (?1, ?2, ?3, ?4, ?5)");
            const auto now = db::unix_now();
            for (const auto& [other, contact] : contacts) {
                const int flags = (contact.is_friend ? 1 : 0) | (contact.ignored ? 2 : 0);
                if (flags == 0) continue;
                insert.bind(1, id).bind(2, static_cast<std::int64_t>(other.counter())).bind(3, flags).bind(4, contact.note).bind(5, now);
                insert.run();
                insert.reset();
            }
            db.prepare(
                  "INSERT INTO character_social_settings (character_guid, appear_offline) VALUES (?1, ?2)"
                  " ON CONFLICT(character_guid) DO UPDATE SET appear_offline = excluded.appear_offline")
                .bind(1, id)
                .bind(2, appear_offline ? 1 : 0)
                .run();
        };
    };
    part.erase = [](db::Database& db, ObjectGuid guid) {
        const auto id = static_cast<std::int64_t>(guid.counter());
        db.prepare("DELETE FROM character_social WHERE character_guid = ?1 OR other_character_guid = ?1").bind(1, id).run();
        db.prepare("DELETE FROM character_social_settings WHERE character_guid = ?1").bind(1, id).run();
    };
    return part;
}

// ----------------------------------------------------------------- load ---

void Social::load(db::Database& db) {
    auto player_guid = [](std::int64_t counter) { return ObjectGuid::make(GuidType::player, static_cast<std::uint64_t>(counter)); };

    auto groups = db.prepare("SELECT group_id, leader_character_guid, loot_method, loot_threshold, master_looter_guid, created_at FROM social_group");
    while (groups.step()) {
        Group group;
        group.id = static_cast<std::uint32_t>(groups.column_int(0));
        group.leader = player_guid(groups.column_int(1));
        group.loot_method = static_cast<LootMethod>(groups.column_int(2));
        group.loot_threshold = static_cast<std::uint8_t>(groups.column_int(3));
        if (groups.column_int(4) != 0) group.master_looter = player_guid(groups.column_int(4));
        group.created_at = groups.column_int(5);
        next_group_id_ = std::max(next_group_id_, group.id + 1);
        groups_[group.id] = std::move(group);
    }
    auto members = db.prepare(
        "SELECT m.group_id, m.character_guid, m.join_order, m.joined_at, c.name, c.level, c.class_id"
        " FROM social_group_member m JOIN characters c ON c.guid = m.character_guid ORDER BY m.join_order");
    while (members.step()) {
        auto it = groups_.find(static_cast<std::uint32_t>(members.column_int(0)));
        if (it == groups_.end()) continue;
        GroupMember member;
        member.guid = player_guid(members.column_int(1));
        member.join_order = static_cast<std::uint64_t>(members.column_int(2));
        member.joined_at = members.column_int(3);
        member.name = members.column_text(4);
        member.level = static_cast<std::uint8_t>(members.column_int(5));
        member.class_id = static_cast<std::uint8_t>(members.column_int(6));
        member.offline_since_ms = world_.now_ms();  // everyone starts offline
        next_join_order_ = std::max(next_join_order_, member.join_order + 1);
        group_by_member_[member.guid] = it->first;
        it->second.members.push_back(std::move(member));
    }
    std::erase_if(groups_, [](const auto& entry) { return entry.second.members.size() < 2; });  // R18 (rows of a broken save)

    auto guilds = db.prepare("SELECT guild_id, name, name_normalized, faction_id, leader_character_guid, motd, created_at FROM guild");
    while (guilds.step()) {
        Guild guild;
        guild.id = static_cast<std::uint32_t>(guilds.column_int(0));
        guild.name = guilds.column_text(1);
        guild.name_key = guilds.column_text(2);
        guild.faction = static_cast<Faction>(guilds.column_int(3));
        guild.leader = player_guid(guilds.column_int(4));
        guild.motd = guilds.column_text(5);
        guild.created_at = guilds.column_int(6);
        next_guild_id_ = std::max(next_guild_id_, guild.id + 1);
        guilds_[guild.id] = std::move(guild);
    }
    auto ranks = db.prepare("SELECT guild_id, rank_id, name, rights FROM guild_rank ORDER BY guild_id, rank_id");
    while (ranks.step()) {
        auto it = guilds_.find(static_cast<std::uint32_t>(ranks.column_int(0)));
        if (it == guilds_.end()) continue;
        it->second.ranks.push_back({static_cast<std::uint8_t>(ranks.column_int(1)), ranks.column_text(2),
                                    static_cast<std::uint32_t>(ranks.column_int(3))});
    }
    auto guild_members = db.prepare(
        "SELECT m.guild_id, m.character_guid, m.rank_id, m.joined_at, c.name, c.level, c.class_id, COALESCE(c.logout_at, 0)"
        " FROM guild_member m JOIN characters c ON c.guid = m.character_guid");
    while (guild_members.step()) {
        auto it = guilds_.find(static_cast<std::uint32_t>(guild_members.column_int(0)));
        if (it == guilds_.end()) continue;
        GuildMember member;
        member.guid = player_guid(guild_members.column_int(1));
        member.rank = static_cast<std::uint8_t>(guild_members.column_int(2));
        member.joined_at = guild_members.column_int(3);
        member.name = guild_members.column_text(4);
        member.level = static_cast<std::uint8_t>(guild_members.column_int(5));
        member.class_id = static_cast<std::uint8_t>(guild_members.column_int(6));
        member.last_seen_at = guild_members.column_int(7);
        guild_by_member_[member.guid] = it->first;
        it->second.members[member.guid] = std::move(member);
    }
    auto cooldowns = db.prepare("SELECT character_guid, can_join_at FROM guild_cooldown");
    while (cooldowns.step()) guild_cooldowns_[player_guid(cooldowns.column_int(0))] = cooldowns.column_int(1);

    log::info("social.loaded", {{"groups", groups_.size()}, {"guilds", guilds_.size()}});
}

}  // namespace tf::s15
