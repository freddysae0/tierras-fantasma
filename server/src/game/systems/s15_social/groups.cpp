// Groups of up to 5 (R12-R20), like WoW's party: invite by name, the invitee
// accepts or declines within 60 s, the group exists from the first accept,
// has a leader and a loot method, and is saved in the database (R19).
#include "common/db/database.hpp"
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s15_social/social.hpp"
#include "game/world.hpp"

#include <algorithm>

namespace tf::s15 {

namespace {
constexpr std::uint64_t kMinuteMs = 60'000;
constexpr std::size_t kMaxNameBytes = 64;
}  // namespace

Group* Social::group_of(ObjectGuid guid) {
    auto it = group_by_member_.find(guid);
    if (it == group_by_member_.end()) return nullptr;
    auto group = groups_.find(it->second);
    return group == groups_.end() ? nullptr : &group->second;
}

const Group* Social::group_of(ObjectGuid guid) const { return const_cast<Social*>(this)->group_of(guid); }

GroupMember Social::make_group_member(const Player& player) {
    GroupMember member;
    member.guid = player.guid();
    member.name = player.name;
    member.level = player.level;
    member.class_id = player.class_id;
    member.join_order = next_join_order_++;
    member.joined_at = unix_now();
    return member;
}

// ------------------------------------------------------------- invite ---

void Social::handle_group_invite(Player& player, Packet& packet) {
    auto name = packet.payload.read_string(kMaxNameBytes);
    if (!name) return metrics().increment("social.malformed");
    auto answer = [&](SocialResult result, const std::string& who) {
        metrics().increment(std::string("group_invites_total.") + result_name(result));
        const Group* group = group_of(player.guid());
        log::info("group.invite", {{"result", result_name(result)}, {"group_size_before", group ? group->members.size() : 1}});
        send_result(player, SocialCommand::SOCIAL_CMD_GROUP_INVITE, result, who);
    };

    auto& state = player.get_or_add<SocialState>();
    if (!state.group_invites.allow(world_.now_ms(), settings_.group_invites_per_minute, kMinuteMs)) {
        return answer(SocialResult::SOCIAL_THROTTLED, *name);  // R15
    }
    const Group* group = group_of(player.guid());
    if (group && group->leader != player.guid()) return answer(SocialResult::SOCIAL_NOT_LEADER, *name);  // R13
    if (group && group->members.size() >= settings_.group_max_members) return answer(SocialResult::SOCIAL_GROUP_FULL, *name);

    // R13: missing, offline, other faction and "ignores you" look the same.
    Player* target = world_.find_player_by_name(*name);
    if (target && target->guid() == player.guid()) return answer(SocialResult::SOCIAL_SELF, *name);
    if (!target || target->faction != player.faction || is_ignoring(*target, player)) {
        return answer(SocialResult::SOCIAL_NOT_AVAILABLE, *name);
    }
    if (group_of(target->guid())) return answer(SocialResult::SOCIAL_ALREADY_IN_GROUP, target->name);
    if (group_invites_.contains(target->guid())) return answer(SocialResult::SOCIAL_INVITE_PENDING, target->name);  // R14

    group_invites_[target->guid()] = {player.guid(), 0, world_.now_ms() + settings_.group_invite_ms};
    ByteBuffer b;
    b.write_string(player.name);
    b.write_u16(static_cast<std::uint16_t>(settings_.group_invite_ms / 1000));
    world_.send_to(*target, {Opcode::SMSG_GROUP_INVITE, std::move(b)});
    answer(SocialResult::SOCIAL_OK, target->name);
}

void Social::handle_group_accept(Player& player) {
    auto fail = [&](SocialResult result) { send_result(player, SocialCommand::SOCIAL_CMD_GROUP_ACCEPT, result); };
    auto it = group_invites_.find(player.guid());
    if (it == group_invites_.end() || it->second.expires_ms <= world_.now_ms()) return fail(SocialResult::SOCIAL_NO_INVITE);
    const ObjectGuid inviter_guid = it->second.inviter;
    group_invites_.erase(it);
    if (group_of(player.guid())) return fail(SocialResult::SOCIAL_ALREADY_IN_GROUP);

    Group* group = group_of(inviter_guid);
    if (group) {
        // Two invitees accepting the last place: the first one wins (single thread).
        if (group->members.size() >= settings_.group_max_members) return fail(SocialResult::SOCIAL_GROUP_FULL);
        group->members.push_back(make_group_member(player));
        group_by_member_[player.guid()] = group->id;
        group_changed(*group, "joined");
    } else {
        Player* inviter = world_.find_player(inviter_guid);
        if (!inviter) return fail(SocialResult::SOCIAL_NOT_AVAILABLE);
        Group created;  // R12: created with the first accept
        created.id = next_group_id_++;
        created.leader = inviter_guid;
        created.created_at = unix_now();
        created.members.push_back(make_group_member(*inviter));
        created.members.push_back(make_group_member(player));
        group = &groups_.emplace(created.id, std::move(created)).first->second;
        group_by_member_[inviter_guid] = group->id;
        group_by_member_[player.guid()] = group->id;
        group_changed(*group, "created");
    }
    send_result(player, SocialCommand::SOCIAL_CMD_GROUP_ACCEPT, SocialResult::SOCIAL_OK);
}

void Social::handle_group_decline(Player& player) {
    auto it = group_invites_.find(player.guid());
    if (it == group_invites_.end()) return send_result(player, SocialCommand::SOCIAL_CMD_GROUP_DECLINE, SocialResult::SOCIAL_NO_INVITE);
    const ObjectGuid inviter = it->second.inviter;
    group_invites_.erase(it);
    send_result(player, SocialCommand::SOCIAL_CMD_GROUP_DECLINE, SocialResult::SOCIAL_OK);
    if (Player* who = world_.find_player(inviter)) {
        send_result(*who, SocialCommand::SOCIAL_CMD_GROUP_DECLINE, SocialResult::SOCIAL_OK, player.name);  // "X declines"
    }
}

// ------------------------------------------------- members and leader ---

void Social::handle_group_uninvite(Player& player, Packet& packet) {
    auto guid = packet.payload.read_u64();
    if (!guid) return metrics().increment("social.malformed");
    auto fail = [&](SocialResult result) { send_result(player, SocialCommand::SOCIAL_CMD_GROUP_UNINVITE, result); };
    Group* group = group_of(player.guid());
    if (!group) return fail(SocialResult::SOCIAL_NOT_IN_GROUP);
    if (group->leader != player.guid()) return fail(SocialResult::SOCIAL_NOT_LEADER);
    const ObjectGuid target{*guid};
    const GroupMember* member = group->member(target);
    if (!member || target == player.guid()) return fail(SocialResult::SOCIAL_INVALID);
    const std::string name = member->name;
    if (Player* kicked = world_.find_player(target)) {
        send_result(*kicked, SocialCommand::SOCIAL_CMD_GROUP_UNINVITE, SocialResult::SOCIAL_OK, player.name);
    }
    remove_from_group(*group, target, "kicked");
    send_result(player, SocialCommand::SOCIAL_CMD_GROUP_UNINVITE, SocialResult::SOCIAL_OK, name);
}

void Social::handle_group_leave(Player& player) {
    Group* group = group_of(player.guid());
    if (!group) return send_result(player, SocialCommand::SOCIAL_CMD_GROUP_LEAVE, SocialResult::SOCIAL_NOT_IN_GROUP);
    send_result(player, SocialCommand::SOCIAL_CMD_GROUP_LEAVE, SocialResult::SOCIAL_OK);
    remove_from_group(*group, player.guid(), "left");
}

void Social::handle_group_set_leader(Player& player, Packet& packet) {
    auto guid = packet.payload.read_u64();
    if (!guid) return metrics().increment("social.malformed");
    auto fail = [&](SocialResult result) { send_result(player, SocialCommand::SOCIAL_CMD_GROUP_SET_LEADER, result); };
    Group* group = group_of(player.guid());
    if (!group) return fail(SocialResult::SOCIAL_NOT_IN_GROUP);
    if (group->leader != player.guid()) return fail(SocialResult::SOCIAL_NOT_LEADER);
    const ObjectGuid target{*guid};
    const GroupMember* member = group->member(target);
    if (!member || target == player.guid() || !world_.find_player(target)) return fail(SocialResult::SOCIAL_NOT_AVAILABLE);
    group->leader = target;
    send_result(player, SocialCommand::SOCIAL_CMD_GROUP_SET_LEADER, SocialResult::SOCIAL_OK, member->name);
    group_changed(*group, "leader_changed");
}

void Social::handle_group_set_loot(Player& player, Packet& packet) {
    auto method = packet.payload.read_u8();
    auto threshold = packet.payload.read_u8();
    auto master = packet.payload.read_u64();
    if (!method || !threshold || !master) return metrics().increment("social.malformed");
    auto fail = [&](SocialResult result) { send_result(player, SocialCommand::SOCIAL_CMD_GROUP_SET_LOOT, result); };
    Group* group = group_of(player.guid());
    if (!group) return fail(SocialResult::SOCIAL_NOT_IN_GROUP);
    if (group->leader != player.guid()) return fail(SocialResult::SOCIAL_NOT_LEADER);
    if (*method > static_cast<std::uint8_t>(LootMethod::LOOT_NEED_GREED) ||
        *threshold < kMinLootThreshold || *threshold > kMaxLootThreshold) {
        return fail(SocialResult::SOCIAL_INVALID);
    }
    const auto loot = static_cast<LootMethod>(*method);
    const ObjectGuid master_guid{*master};
    if (loot == LootMethod::LOOT_MASTER && !group->member(master_guid)) return fail(SocialResult::SOCIAL_INVALID);
    group->loot_method = loot;
    group->loot_threshold = *threshold;
    group->master_looter = loot == LootMethod::LOOT_MASTER ? master_guid : ObjectGuid{};
    send_result(player, SocialCommand::SOCIAL_CMD_GROUP_SET_LOOT, SocialResult::SOCIAL_OK);
    group_changed(*group, "loot_changed");
}

// ------------------------------------------------------------ changes ---

void Social::remove_from_group(Group& group, ObjectGuid guid, const char* action) {
    std::erase_if(group.members, [&](const GroupMember& m) { return m.guid == guid; });
    group_by_member_.erase(guid);
    send_empty_group_list(guid);
    if (group.members.size() < 2) return disband_group(group);  // R18
    if (group.master_looter == guid) {
        group.loot_method = LootMethod::LOOT_NEED_GREED;
        group.master_looter = {};
    }
    if (group.leader == guid) promote_senior_leader(group);  // R17
    group_changed(group, action);
}

// R17: the member that has been in the group longest (online first).
void Social::promote_senior_leader(Group& group) {
    const GroupMember* chosen = nullptr;
    for (const auto& member : group.members) {  // already in join order
        if (member.guid == group.leader) continue;
        if (world_.find_player(member.guid)) {
            chosen = &member;
            break;
        }
        if (!chosen) chosen = &member;
    }
    if (chosen) group.leader = chosen->guid;
}

void Social::disband_group(Group& group) {
    const auto id = group.id;
    for (const auto& member : group.members) {
        group_by_member_.erase(member.guid);
        send_empty_group_list(member.guid);
    }
    log::info("group.changed", {{"action", "disbanded"}, {"group_size", 0}, {"group_type", "party"}});
    delete_group_rows(id);
    groups_.erase(id);  // `group` dangles from here
    world_.events().publish(GroupChanged{id});
}

void Social::group_changed(const Group& group, const char* action) {
    log::info("group.changed", {{"action", action}, {"group_size", group.members.size()}, {"group_type", "party"}});
    persist_group(group);
    send_group_list(group);
    world_.events().publish(GroupChanged{group.id});
}

// R17: a leader offline for 5 minutes hands over the group.
void Social::update_groups() {
    const auto now = world_.now_ms();
    for (auto& [id, group] : groups_) {
        if (world_.find_player(group.leader)) continue;
        const GroupMember* leader = group.member(group.leader);
        if (!leader || now - leader->offline_since_ms < settings_.leader_offline_ms) continue;
        const ObjectGuid old_leader = group.leader;
        promote_senior_leader(group);
        if (group.leader != old_leader && world_.find_player(group.leader)) {
            group_changed(group, "leader_changed");
        } else {
            group.leader = old_leader;  // nobody online to take it: keep it until someone is
        }
    }
}

// ------------------------------------------------------------ packets ---

void Social::send_group_list(const Group& group, ObjectGuid going_offline) {
    ByteBuffer b;
    b.write_u32(group.id);
    b.write_u64(group.leader.raw);
    b.write_u8(static_cast<std::uint8_t>(group.loot_method));
    b.write_u8(group.loot_threshold);
    b.write_u64(group.master_looter.raw);
    b.write_u8(static_cast<std::uint8_t>(group.members.size()));
    for (const auto& member : group.members) {
        const bool online = member.guid != going_offline && world_.find_player(member.guid) != nullptr;
        b.write_u64(member.guid.raw);
        b.write_string(member.name);
        b.write_u8(online ? 1 : 0);
        b.write_u8(member.level);
        b.write_u8(member.class_id);
    }
    const Packet packet{Opcode::SMSG_GROUP_LIST, std::move(b)};
    for (const auto& member : group.members) {
        if (member.guid == going_offline) continue;
        if (Player* player = world_.find_player(member.guid)) world_.send_to(*player, packet);
    }
}

void Social::send_empty_group_list(ObjectGuid guid) {
    Player* player = world_.find_player(guid);
    if (!player) return;
    ByteBuffer b;
    b.write_u32(0);
    b.write_u64(0);
    b.write_u8(0);
    b.write_u8(0);
    b.write_u64(0);
    b.write_u8(0);
    world_.send_to(*player, {Opcode::SMSG_GROUP_LIST, std::move(b)});
}

// -------------------------------------------------------- persistence ---

// The whole group is rewritten on every change: at most 5 rows.
void Social::persist_group(const Group& group) {
    struct Row {
        std::int64_t guid;
        std::int64_t join_order;
        std::int64_t joined_at;
    };
    std::vector<Row> rows;
    for (const auto& m : group.members) {
        rows.push_back({static_cast<std::int64_t>(m.guid.counter()), static_cast<std::int64_t>(m.join_order), m.joined_at});
    }
    const auto id = static_cast<std::int64_t>(group.id);
    const auto leader = static_cast<std::int64_t>(group.leader.counter());
    const int loot = static_cast<int>(group.loot_method);
    const int threshold = group.loot_threshold;
    const auto master = static_cast<std::int64_t>(group.master_looter.counter());
    const auto created = group.created_at;
    world_.characters_db().post([=, rows = std::move(rows)](db::Database& db) {
        db::Transaction tx(db);
        db.prepare(
              "INSERT INTO social_group (group_id, leader_character_guid, loot_method, loot_threshold, master_looter_guid, created_at)"
              " VALUES (?1, ?2, ?3, ?4, ?5, ?6) ON CONFLICT(group_id) DO UPDATE SET"
              " leader_character_guid = excluded.leader_character_guid, loot_method = excluded.loot_method,"
              " loot_threshold = excluded.loot_threshold, master_looter_guid = excluded.master_looter_guid")
            .bind(1, id).bind(2, leader).bind(3, loot).bind(4, threshold).bind(5, master).bind(6, created)
            .run();
        db.prepare("DELETE FROM social_group_member WHERE group_id = ?1").bind(1, id).run();
        auto insert = db.prepare(
            "INSERT INTO social_group_member (group_id, character_guid, join_order, joined_at) VALUES (?1, ?2, ?3, ?4)");
        for (const auto& row : rows) {
            insert.bind(1, id).bind(2, row.guid).bind(3, row.join_order).bind(4, row.joined_at);
            insert.run();
            insert.reset();
        }
        tx.commit();
    });
}

void Social::delete_group_rows(std::uint32_t group_id) {
    const auto id = static_cast<std::int64_t>(group_id);
    world_.characters_db().post([id](db::Database& db) {
        db::Transaction tx(db);
        db.prepare("DELETE FROM social_group_member WHERE group_id = ?1").bind(1, id).run();
        db.prepare("DELETE FROM social_group WHERE group_id = ?1").bind(1, id).run();
        tx.commit();
    });
}

}  // namespace tf::s15
