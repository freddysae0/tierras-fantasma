// Guilds ("hermandades", decision C6): R29-R35, R38 (message of the day) and
// R40 (roster). Founded directly by paying their cost with IMoney; the charter
// with signatures (R27-R28) comes later.
//
// Ranks: index 0 is the guild master, higher numbers are lower ranks. Every
// action reads the actor's rank and rights from the server's memory (the
// client never sends them) and only touches lower ranks (R31).
#include "common/db/database.hpp"
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s11_money.hpp"
#include "game/systems/s15_social/names.hpp"
#include "game/systems/s15_social/social.hpp"
#include "game/world.hpp"

#include <algorithm>

namespace tf::s15 {

namespace {
constexpr std::uint64_t kMinuteMs = 60'000;
constexpr std::size_t kMaxNameBytes = 96;
constexpr std::size_t kMaxTextBytes = 4 * kMaxMotdLength;
constexpr std::int64_t kDaySeconds = 86'400;

const char* size_bucket(std::size_t members) {
    if (members <= 10) return "1-10";
    if (members <= 50) return "11-50";
    return "51-250";
}

constexpr std::uint32_t right(GuildRight r) { return static_cast<std::uint32_t>(r); }
}  // namespace

Guild* Social::guild_of(ObjectGuid guid) {
    auto it = guild_by_member_.find(guid);
    if (it == guild_by_member_.end()) return nullptr;
    auto guild = guilds_.find(it->second);
    return guild == guilds_.end() ? nullptr : &guild->second;
}

const Guild* Social::guild_of(ObjectGuid guid) const { return const_cast<Social*>(this)->guild_of(guid); }

void Social::guild_result(const Player& player, SocialCommand command, const char* action, SocialResult result,
                          const Guild* guild, const std::string& name) {
    metrics().increment(std::string("guild_actions_total.") + action + "." + result_name(result));
    log::info("guild.action", {{"action", action},
                               {"result", result_name(result)},
                               {"guild_size_bucket", size_bucket(guild ? guild->members.size() : 0)}});
    send_result(player, command, result, name);
}

GuildMember* Social::guild_actor(Player& player, SocialCommand command, const char* action, std::uint32_t needed, Guild*& guild) {
    guild = guild_of(player.guid());
    if (!guild) {
        guild_result(player, command, action, SocialResult::SOCIAL_NOT_IN_GUILD, nullptr);
        return nullptr;
    }
    GuildMember& member = guild->members.at(player.guid());
    const std::uint32_t rights = member.rank < guild->ranks.size() ? guild->ranks[member.rank].rights : 0;
    if ((rights & needed) != needed) {
        guild_result(player, command, action, SocialResult::SOCIAL_NO_PERMISSION, guild);
        return nullptr;
    }
    return &member;
}

// --------------------------------------------------------------- create ---

void Social::handle_guild_create(Player& player, Packet& packet) {
    auto name = packet.payload.read_string(kMaxNameBytes);
    if (!name) return metrics().increment("social.malformed");
    constexpr auto cmd = SocialCommand::SOCIAL_CMD_GUILD_CREATE;
    auto fail = [&](SocialResult result) { guild_result(player, cmd, "create", result, nullptr, *name); };

    if (guild_of(player.guid())) return fail(SocialResult::SOCIAL_ALREADY_IN_GUILD);
    if (player.level < settings_.guild_create_level) return fail(SocialResult::SOCIAL_LEVEL_TOO_LOW);
    if (!is_valid_guild_name(*name)) return fail(SocialResult::SOCIAL_NAME_INVALID);  // R29
    const std::string key = guild_name_key(*name);
    for (const auto& [id, guild] : guilds_) {
        if (guild.name_key == key) return fail(SocialResult::SOCIAL_NAME_TAKEN);
    }
    if (auto it = guild_cooldowns_.find(player.guid()); it != guild_cooldowns_.end() && it->second > unix_now()) {
        return fail(SocialResult::SOCIAL_COOLDOWN);  // R34: founding is joining too
    }
    if (settings_.guild_create_cost > 0) {
        IMoney* money = world_.services().get<IMoney>();
        if (!money) return fail(SocialResult::SOCIAL_NOT_AVAILABLE);
        if (money->money(player) < settings_.guild_create_cost ||
            !money->modify_money(player, -static_cast<std::int64_t>(settings_.guild_create_cost), MoneyReason::other)) {
            return fail(SocialResult::SOCIAL_NOT_ENOUGH_MONEY);
        }
    }

    Guild created;
    created.id = next_guild_id_++;
    created.name = *name;
    created.name_key = key;
    created.faction = player.faction;
    created.leader = player.guid();
    created.created_at = unix_now();
    created.ranks = default_ranks_;
    Guild& guild = guilds_.emplace(created.id, std::move(created)).first->second;
    persist_guild(guild);
    add_guild_member(guild, player, 0);

    log::info("guild.created", {{"members", guild.members.size()}, {"age_days", 0}});
    guild_result(player, cmd, "create", SocialResult::SOCIAL_OK, &guild, guild.name);
    send_roster(player, guild);
}

// --------------------------------------------------------------- invite ---

void Social::handle_guild_invite(Player& player, Packet& packet) {
    auto name = packet.payload.read_string(kMaxNameBytes);
    if (!name) return metrics().increment("social.malformed");
    constexpr auto cmd = SocialCommand::SOCIAL_CMD_GUILD_INVITE;
    Guild* guild = nullptr;
    if (!guild_actor(player, cmd, "invite", right(GuildRight::invite), guild)) return;
    auto fail = [&](SocialResult result, const std::string& who) { guild_result(player, cmd, "invite", result, guild, who); };

    auto& state = player.get_or_add<SocialState>();
    if (!state.guild_invites.allow(world_.now_ms(), settings_.guild_invites_per_minute, kMinuteMs)) {
        return fail(SocialResult::SOCIAL_THROTTLED, *name);
    }
    Player* target = world_.find_player_by_name(*name);
    if (target && target->guid() == player.guid()) return fail(SocialResult::SOCIAL_SELF, *name);
    // R32: missing, offline, other faction and "ignores you" look the same.
    if (!target || target->faction != guild->faction || is_ignoring(*target, player)) {
        return fail(SocialResult::SOCIAL_NOT_AVAILABLE, *name);
    }
    if (guild_of(target->guid())) return fail(SocialResult::SOCIAL_ALREADY_IN_GUILD, target->name);
    if (guild_invites_.contains(target->guid())) return fail(SocialResult::SOCIAL_INVITE_PENDING, target->name);
    if (guild->members.size() >= settings_.guild_max_members) return fail(SocialResult::SOCIAL_GUILD_FULL, target->name);  // R30

    guild_invites_[target->guid()] = {player.guid(), guild->id, world_.now_ms() + settings_.guild_invite_ms};
    ByteBuffer b;
    b.write_string(player.name);
    b.write_string(guild->name);
    b.write_u16(static_cast<std::uint16_t>(settings_.guild_invite_ms / 1000));
    world_.send_to(*target, {Opcode::SMSG_GUILD_INVITE, std::move(b)});
    fail(SocialResult::SOCIAL_OK, target->name);
}

void Social::handle_guild_accept(Player& player) {
    constexpr auto cmd = SocialCommand::SOCIAL_CMD_GUILD_ACCEPT;
    auto it = guild_invites_.find(player.guid());
    if (it == guild_invites_.end() || it->second.expires_ms <= world_.now_ms()) {
        return guild_result(player, cmd, "accept", SocialResult::SOCIAL_NO_INVITE, nullptr);
    }
    const auto guild_id = it->second.guild_id;
    guild_invites_.erase(it);
    auto found = guilds_.find(guild_id);
    Guild* guild = found == guilds_.end() ? nullptr : &found->second;
    auto fail = [&](SocialResult result) { guild_result(player, cmd, "accept", result, guild); };
    if (!guild || guild->faction != player.faction) return fail(SocialResult::SOCIAL_NOT_AVAILABLE);
    if (guild_of(player.guid())) return fail(SocialResult::SOCIAL_ALREADY_IN_GUILD);
    if (auto cd = guild_cooldowns_.find(player.guid()); cd != guild_cooldowns_.end() && cd->second > unix_now()) {
        return fail(SocialResult::SOCIAL_COOLDOWN);  // R34
    }
    if (guild->members.size() >= settings_.guild_max_members) return fail(SocialResult::SOCIAL_GUILD_FULL);

    add_guild_member(*guild, player, static_cast<std::uint8_t>(guild->ranks.size() - 1));  // R33: lowest rank
    guild_result(player, cmd, "accept", SocialResult::SOCIAL_OK, guild, guild->name);
    broadcast_guild_event(*guild, GuildEvent::GUILD_EVENT_JOINED, player.name, {}, guild->members.at(player.guid()).rank);
    send_roster(player, *guild);
}

void Social::handle_guild_decline(Player& player) {
    auto it = guild_invites_.find(player.guid());
    if (it == guild_invites_.end()) return send_result(player, SocialCommand::SOCIAL_CMD_GUILD_DECLINE, SocialResult::SOCIAL_NO_INVITE);
    const ObjectGuid inviter = it->second.inviter;
    guild_invites_.erase(it);
    send_result(player, SocialCommand::SOCIAL_CMD_GUILD_DECLINE, SocialResult::SOCIAL_OK);
    if (Player* who = world_.find_player(inviter)) {
        send_result(*who, SocialCommand::SOCIAL_CMD_GUILD_DECLINE, SocialResult::SOCIAL_OK, player.name);
    }
}

void Social::update_guild_invites() {
    const auto now = world_.now_ms();
    std::erase_if(guild_invites_, [now](const auto& entry) { return entry.second.expires_ms <= now; });
}

// --------------------------------------------------------------- roster ---

void Social::handle_guild_roster(Player& player) {
    constexpr auto cmd = SocialCommand::SOCIAL_CMD_GUILD_ROSTER;
    const Guild* guild = guild_of(player.guid());
    if (!guild) return send_result(player, cmd, SocialResult::SOCIAL_NOT_IN_GUILD);
    auto& state = player.get_or_add<SocialState>();
    const auto now = world_.now_ms();
    if (state.roster_sent && now - state.last_roster_ms < settings_.roster_interval_ms) {
        return send_result(player, cmd, SocialResult::SOCIAL_THROTTLED);  // R40
    }
    send_roster(player, *guild);
}

void Social::send_roster(Player& player, const Guild& guild) {
    auto& state = player.get_or_add<SocialState>();
    state.roster_sent = true;
    state.last_roster_ms = world_.now_ms();
    const auto now = unix_now();
    ByteBuffer b;
    b.write_u32(guild.id);
    b.write_string(guild.name);
    b.write_string(guild.motd);
    b.write_u8(static_cast<std::uint8_t>(guild.ranks.size()));
    for (const auto& rank : guild.ranks) {
        b.write_u8(rank.id);
        b.write_string(rank.name);
        b.write_u32(rank.rights);
    }
    // The array count is a u8: a roster of more than 255 members is cut
    // (only with Social.Guild.MaxMembers above 255).
    const auto count = std::min<std::size_t>(guild.members.size(), 255);
    b.write_u8(static_cast<std::uint8_t>(count));
    std::size_t written = 0;
    for (const auto& [guid, member] : guild.members) {
        if (written++ == count) break;
        const Player* online = world_.find_player(guid);
        const auto days = online ? 0 : std::clamp<std::int64_t>((now - member.last_seen_at) / kDaySeconds, 0, 0xFFFF);
        b.write_u64(guid.raw);
        b.write_string(member.name);
        b.write_u8(member.rank);
        b.write_u8(online ? online->level : member.level);
        b.write_u8(member.class_id);
        b.write_u8(online ? 1 : 0);
        b.write_u32(online ? zone_of(*online) : 0);
        b.write_u16(static_cast<std::uint16_t>(days));
    }
    world_.send_to(player, {Opcode::SMSG_GUILD_ROSTER, std::move(b)});
}

// -------------------------------------------------------- leave, remove ---

void Social::handle_guild_leave(Player& player) {
    constexpr auto cmd = SocialCommand::SOCIAL_CMD_GUILD_LEAVE;
    Guild* guild = nullptr;
    GuildMember* actor = guild_actor(player, cmd, "leave", 0, guild);
    if (!actor) return;
    if (actor->rank == 0) {
        // R34: the guild master hands the guild over first, unless alone.
        if (guild->members.size() > 1) return guild_result(player, cmd, "leave", SocialResult::SOCIAL_IS_GUILD_MASTER, guild);
        guild_result(player, cmd, "leave", SocialResult::SOCIAL_OK, guild, guild->name);
        return disband_guild(*guild);
    }
    const std::string guild_name = guild->name;
    remove_guild_member(*guild, player.guid(), GuildEvent::GUILD_EVENT_LEFT, player.name);
    guild_result(player, cmd, "leave", SocialResult::SOCIAL_OK, guild, guild_name);
}

void Social::handle_guild_remove(Player& player, Packet& packet) {
    auto guid = packet.payload.read_u64();
    if (!guid) return metrics().increment("social.malformed");
    constexpr auto cmd = SocialCommand::SOCIAL_CMD_GUILD_REMOVE;
    Guild* guild = nullptr;
    GuildMember* actor = guild_actor(player, cmd, "remove", right(GuildRight::remove), guild);
    if (!actor) return;
    const ObjectGuid target_guid{*guid};
    auto target = guild->members.find(target_guid);
    if (target == guild->members.end() || target_guid == player.guid()) {
        return guild_result(player, cmd, "remove", SocialResult::SOCIAL_INVALID, guild);
    }
    if (target->second.rank <= actor->rank) return guild_result(player, cmd, "remove", SocialResult::SOCIAL_RANK_TOO_HIGH, guild);  // R31
    const std::string name = target->second.name;
    remove_guild_member(*guild, target_guid, GuildEvent::GUILD_EVENT_REMOVED, player.name);
    guild_result(player, cmd, "remove", SocialResult::SOCIAL_OK, guild, name);
}

// ------------------------------------------------------- motd and ranks ---

void Social::handle_guild_motd(Player& player, Packet& packet) {
    auto text = packet.payload.read_string(kMaxTextBytes);
    if (!text) return metrics().increment("social.malformed");
    constexpr auto cmd = SocialCommand::SOCIAL_CMD_GUILD_MOTD;
    Guild* guild = nullptr;
    GuildMember* actor = guild_actor(player, cmd, "motd", right(GuildRight::set_motd), guild);
    if (!actor) return;
    if (utf8_length(*text) > kMaxMotdLength) return guild_result(player, cmd, "motd", SocialResult::SOCIAL_INVALID, guild);  // R38
    guild->motd = *text;
    persist_guild(*guild);
    guild_result(player, cmd, "motd", SocialResult::SOCIAL_OK, guild);
    broadcast_guild_event(*guild, GuildEvent::GUILD_EVENT_MOTD, player.name, guild->motd, actor->rank);
}

void Social::handle_guild_ranks(Player& player, Packet& packet) {
    auto action = packet.payload.read_u8();
    auto rank_id = packet.payload.read_u8();
    auto name = packet.payload.read_string(4 * kMaxRankNameLength);
    auto rights = packet.payload.read_u32();
    if (!action || !rank_id || !name || !rights) return metrics().increment("social.malformed");
    constexpr auto cmd = SocialCommand::SOCIAL_CMD_GUILD_RANKS;
    Guild* guild = nullptr;
    GuildMember* actor = guild_actor(player, cmd, "ranks", right(GuildRight::manage_ranks), guild);
    if (!actor) return;
    auto answer = [&](SocialResult result) { guild_result(player, cmd, "ranks", result, guild); };
    const std::uint32_t own_rights = guild->ranks[actor->rank].rights;
    const auto name_length = utf8_length(*name);
    const bool name_ok = name_length >= 1 && name_length <= kMaxRankNameLength;

    switch (static_cast<GuildRankAction>(*action)) {
        case GuildRankAction::GUILD_RANK_EDIT:
            if (*rank_id >= guild->ranks.size() || !name_ok || (*rights & ~kAllGuildRights) != 0) return answer(SocialResult::SOCIAL_INVALID);
            if (*rank_id <= actor->rank) return answer(SocialResult::SOCIAL_RANK_TOO_HIGH);  // only lower ranks
            if ((*rights & ~own_rights) != 0) return answer(SocialResult::SOCIAL_NO_PERMISSION);  // no escalation
            guild->ranks[*rank_id].name = *name;
            guild->ranks[*rank_id].rights = *rights;
            break;
        case GuildRankAction::GUILD_RANK_ADD:
            if (guild->ranks.size() >= kMaxGuildRanks || !name_ok || (*rights & ~kAllGuildRights) != 0) return answer(SocialResult::SOCIAL_INVALID);
            if ((*rights & ~own_rights) != 0) return answer(SocialResult::SOCIAL_NO_PERMISSION);
            guild->ranks.push_back({static_cast<std::uint8_t>(guild->ranks.size()), *name, *rights});
            break;
        case GuildRankAction::GUILD_RANK_DELETE: {
            // Only the last rank, with nobody in it, keeping at least two (R30).
            if (*rank_id + 1u != guild->ranks.size() || guild->ranks.size() <= kMinGuildRanks) return answer(SocialResult::SOCIAL_INVALID);
            if (*rank_id <= actor->rank) return answer(SocialResult::SOCIAL_RANK_TOO_HIGH);
            const bool used = std::any_of(guild->members.begin(), guild->members.end(),
                                          [&](const auto& entry) { return entry.second.rank == *rank_id; });
            if (used) return answer(SocialResult::SOCIAL_INVALID);
            guild->ranks.pop_back();
            break;
        }
        default:
            return answer(SocialResult::SOCIAL_INVALID);
    }
    persist_guild(*guild);
    answer(SocialResult::SOCIAL_OK);
    broadcast_guild_event(*guild, GuildEvent::GUILD_EVENT_RANKS, player.name, {}, *rank_id);
}

void Social::handle_guild_promote(Player& player, Packet& packet, bool promote) {
    auto guid = packet.payload.read_u64();
    if (!guid) return metrics().increment("social.malformed");
    const auto cmd = promote ? SocialCommand::SOCIAL_CMD_GUILD_PROMOTE : SocialCommand::SOCIAL_CMD_GUILD_DEMOTE;
    const char* action = promote ? "promote" : "demote";
    Guild* guild = nullptr;
    GuildMember* actor = guild_actor(player, cmd, action, right(promote ? GuildRight::promote : GuildRight::demote), guild);
    if (!actor) return;
    auto answer = [&](SocialResult result, const std::string& who = {}) { guild_result(player, cmd, action, result, guild, who); };
    auto target = guild->members.find(ObjectGuid{*guid});
    if (target == guild->members.end() || target->first == player.guid()) return answer(SocialResult::SOCIAL_INVALID);
    GuildMember& member = target->second;
    if (member.rank <= actor->rank) return answer(SocialResult::SOCIAL_RANK_TOO_HIGH, member.name);  // R31
    std::uint8_t new_rank = member.rank;
    if (promote) {
        new_rank = static_cast<std::uint8_t>(member.rank - 1);
        if (new_rank <= actor->rank) return answer(SocialResult::SOCIAL_RANK_TOO_HIGH, member.name);  // never to one's own rank
    } else {
        new_rank = static_cast<std::uint8_t>(member.rank + 1);
        if (new_rank >= guild->ranks.size()) return answer(SocialResult::SOCIAL_INVALID, member.name);
    }
    member.rank = new_rank;
    persist_guild_member(*guild, member);
    answer(SocialResult::SOCIAL_OK, member.name);
    broadcast_guild_event(*guild, promote ? GuildEvent::GUILD_EVENT_PROMOTED : GuildEvent::GUILD_EVENT_DEMOTED, player.name,
                          member.name, new_rank);
}

// R35: the guild master names another one and goes to rank 1.
void Social::handle_guild_set_leader(Player& player, Packet& packet) {
    auto guid = packet.payload.read_u64();
    if (!guid) return metrics().increment("social.malformed");
    constexpr auto cmd = SocialCommand::SOCIAL_CMD_GUILD_SET_LEADER;
    Guild* guild = nullptr;
    GuildMember* actor = guild_actor(player, cmd, "set_leader", 0, guild);
    if (!actor) return;
    if (actor->rank != 0) return guild_result(player, cmd, "set_leader", SocialResult::SOCIAL_NO_PERMISSION, guild);
    auto target = guild->members.find(ObjectGuid{*guid});
    if (target == guild->members.end() || target->first == player.guid()) {
        return guild_result(player, cmd, "set_leader", SocialResult::SOCIAL_INVALID, guild);
    }
    target->second.rank = 0;
    actor->rank = 1;
    guild->leader = target->first;
    persist_guild(*guild);
    persist_guild_member(*guild, target->second);
    persist_guild_member(*guild, *actor);
    guild_result(player, cmd, "set_leader", SocialResult::SOCIAL_OK, guild, target->second.name);
    broadcast_guild_event(*guild, GuildEvent::GUILD_EVENT_LEADER, player.name, target->second.name, 0);
}

// ------------------------------------------------------------ members ---

void Social::add_guild_member(Guild& guild, const Player& player, std::uint8_t rank) {
    GuildMember member;
    member.guid = player.guid();
    member.name = player.name;
    member.rank = rank;
    member.level = player.level;
    member.class_id = player.class_id;
    member.joined_at = unix_now();
    member.last_seen_at = member.joined_at;
    guild.members[member.guid] = member;
    guild_by_member_[member.guid] = guild.id;
    persist_guild_member(guild, member);
}

void Social::remove_guild_member(Guild& guild, ObjectGuid guid, GuildEvent event, const std::string& actor_name) {
    auto it = guild.members.find(guid);
    if (it == guild.members.end()) return;
    const std::string name = it->second.name;
    broadcast_guild_event(guild, event, actor_name, name, it->second.rank);  // the one leaving hears it too
    guild.members.erase(it);
    guild_by_member_.erase(guid);
    delete_guild_member_row(guid);
    const auto can_join_at = unix_now() + settings_.guild_join_cooldown_s;  // R34
    guild_cooldowns_[guid] = can_join_at;
    persist_cooldown(guid, can_join_at);
}

void Social::disband_guild(Guild& guild) {
    const auto id = guild.id;
    log::info("guild.disbanded", {{"members", guild.members.size()}, {"age_days", (unix_now() - guild.created_at) / kDaySeconds}});
    for (const auto& [guid, member] : guild.members) guild_by_member_.erase(guid);
    std::erase_if(guild_invites_, [id](const auto& entry) { return entry.second.guild_id == id; });
    guilds_.erase(id);  // `guild` dangles from here
    const auto db_id = static_cast<std::int64_t>(id);
    world_.characters_db().post([db_id](db::Database& db) {
        db::Transaction tx(db);
        db.prepare("DELETE FROM guild_member WHERE guild_id = ?1").bind(1, db_id).run();
        db.prepare("DELETE FROM guild_rank WHERE guild_id = ?1").bind(1, db_id).run();
        db.prepare("DELETE FROM guild WHERE guild_id = ?1").bind(1, db_id).run();
        tx.commit();
    });
}

void Social::broadcast_guild_event(const Guild& guild, GuildEvent event, const std::string& name,
                                   const std::string& target_name, std::uint8_t rank) {
    ByteBuffer b;
    b.write_u8(static_cast<std::uint8_t>(event));
    b.write_string(name);
    b.write_string(target_name);
    b.write_u8(rank);
    const Packet packet{Opcode::SMSG_GUILD_EVENT, std::move(b)};
    for (const auto& [guid, member] : guild.members) {
        if (Player* player = world_.find_player(guid)) world_.send_to(*player, packet);
    }
}

// -------------------------------------------------------- persistence ---

void Social::persist_guild(const Guild& guild) {
    const auto id = static_cast<std::int64_t>(guild.id);
    const std::string name = guild.name, key = guild.name_key, motd = guild.motd;
    const int faction = static_cast<int>(guild.faction);
    const auto leader = static_cast<std::int64_t>(guild.leader.counter());
    const auto created = guild.created_at;
    const auto ranks = guild.ranks;
    world_.characters_db().post([=](db::Database& db) {
        db::Transaction tx(db);
        db.prepare(
              "INSERT INTO guild (guild_id, name, name_normalized, faction_id, leader_character_guid, motd, created_at)"
              " VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7) ON CONFLICT(guild_id) DO UPDATE SET"
              " name = excluded.name, name_normalized = excluded.name_normalized,"
              " leader_character_guid = excluded.leader_character_guid, motd = excluded.motd")
            .bind(1, id).bind(2, name).bind(3, key).bind(4, faction).bind(5, leader).bind(6, motd).bind(7, created)
            .run();
        db.prepare("DELETE FROM guild_rank WHERE guild_id = ?1").bind(1, id).run();
        auto insert = db.prepare("INSERT INTO guild_rank (guild_id, rank_id, name, rights) VALUES (?1, ?2, ?3, ?4)");
        for (const auto& rank : ranks) {
            insert.bind(1, id).bind(2, static_cast<int>(rank.id)).bind(3, rank.name).bind(4, rank.rights);
            insert.run();
            insert.reset();
        }
        tx.commit();
    });
}

void Social::persist_guild_member(const Guild& guild, const GuildMember& member) {
    const auto guild_id = static_cast<std::int64_t>(guild.id);
    const auto guid = static_cast<std::int64_t>(member.guid.counter());
    const int rank = member.rank;
    const auto joined = member.joined_at;
    world_.characters_db().post([=](db::Database& db) {
        db.prepare(
              "INSERT INTO guild_member (guild_id, character_guid, rank_id, joined_at) VALUES (?1, ?2, ?3, ?4)"
              " ON CONFLICT(character_guid) DO UPDATE SET guild_id = excluded.guild_id, rank_id = excluded.rank_id")
            .bind(1, guild_id).bind(2, guid).bind(3, rank).bind(4, joined)
            .run();
    });
}

void Social::delete_guild_member_row(ObjectGuid guid) {
    const auto id = static_cast<std::int64_t>(guid.counter());
    world_.characters_db().post([id](db::Database& db) {
        db.prepare("DELETE FROM guild_member WHERE character_guid = ?1").bind(1, id).run();
    });
}

void Social::persist_cooldown(ObjectGuid guid, std::int64_t can_join_at) {
    const auto id = static_cast<std::int64_t>(guid.counter());
    world_.characters_db().post([id, can_join_at](db::Database& db) {
        db.prepare(
              "INSERT INTO guild_cooldown (character_guid, can_join_at) VALUES (?1, ?2)"
              " ON CONFLICT(character_guid) DO UPDATE SET can_join_at = excluded.can_join_at")
            .bind(1, id).bind(2, can_join_at)
            .run();
    });
}

}  // namespace tf::s15
