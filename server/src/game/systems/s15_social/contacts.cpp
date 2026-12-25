// Friends and ignored (R1-R11). One map of contacts per character; a contact
// can be friend, ignored or neither (then it is erased).
//
// Privacy (R5): the online status, level and zone of a friend are sent only
// if the friendship is mutual, and never while the friend appears offline (R6).
#include "common/db/database.hpp"
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/systems/s15_social/names.hpp"
#include "game/systems/s15_social/social.hpp"
#include "game/world.hpp"

namespace tf::s15 {

namespace {
constexpr std::uint64_t kMinuteMs = 60'000;
constexpr std::size_t kMaxNameBytes = 64;
constexpr std::size_t kMaxNoteBytes = 4 * kMaxNoteLength;  // UTF-8: up to 4 bytes per character
}  // namespace

// ------------------------------------------------------------- queries ---

bool Social::visible_online(ObjectGuid guid) const {
    Player* player = world_.find_player(guid);
    return player && !appears_offline(*player);
}

bool Social::is_mutual(const Player& owner, ObjectGuid other) const {
    const auto* state = owner.get<SocialState>();
    if (!state) return false;
    auto it = state->contacts.find(other);
    if (it == state->contacts.end() || !it->second.is_friend) return false;
    if (const Player* online = world_.find_player(other)) return lists_as_friend(online->get<SocialState>(), owner.guid());
    return it->second.reverse_friend;
}

// ------------------------------------------------------------- packets ---

void Social::send_friend_list(Player& player) {
    const auto& state = player.get_or_add<SocialState>();
    ByteBuffer b;
    std::uint8_t friends = 0, ignores = 0;
    for (const auto& [guid, contact] : state.contacts) {
        friends += contact.is_friend ? 1 : 0;
        ignores += contact.ignored ? 1 : 0;
    }
    b.write_u8(friends);
    for (const auto& [guid, contact] : state.contacts) {
        if (!contact.is_friend) continue;
        const bool mutual = is_mutual(player, guid);
        const Player* other = mutual && visible_online(guid) ? world_.find_player(guid) : nullptr;
        b.write_u64(guid.raw);
        b.write_string(contact.name);
        b.write_u8(mutual ? 1 : 0);
        b.write_u8(other ? 1 : 0);
        b.write_u8(other ? other->level : 0);
        b.write_u8(other ? other->class_id : 0);
        b.write_u32(other ? zone_of(*other) : 0);
        b.write_string(contact.note);
    }
    b.write_u8(ignores);
    for (const auto& [guid, contact] : state.contacts) {
        if (!contact.ignored) continue;
        b.write_u64(guid.raw);
        b.write_string(contact.name);
    }
    world_.send_to(player, {Opcode::SMSG_FRIEND_LIST, std::move(b)});
}

void Social::send_friend_status(const Player& to, FriendStatus status, ObjectGuid other, const std::string& name) {
    const bool mutual = status != FriendStatus::FRIEND_REMOVED && is_mutual(to, other);
    const Player* friend_player = world_.find_player(other);
    const bool online = mutual && friend_player &&
                        (status == FriendStatus::FRIEND_ONLINE || (status == FriendStatus::FRIEND_ADDED && visible_online(other)));
    ByteBuffer b;
    b.write_u8(static_cast<std::uint8_t>(status));
    b.write_u64(other.raw);
    b.write_string(name);
    b.write_u8(mutual ? 1 : 0);
    b.write_u8(online ? 1 : 0);
    b.write_u8(online ? friend_player->level : 0);
    b.write_u8(online ? friend_player->class_id : 0);
    b.write_u32(online ? zone_of(*friend_player) : 0);
    world_.send_to(to, {Opcode::SMSG_FRIEND_STATUS, std::move(b)});
}

// R7: only mutual friends that are online hear it; nobody while appearing offline.
void Social::notify_friends_presence(Player& player, bool online) {
    const auto* state = player.get<SocialState>();
    if (!state || state->appear_offline) return;
    for (const auto& [guid, contact] : state->contacts) {
        if (!contact.is_friend) continue;
        Player* other = world_.find_player(guid);
        if (!other || !is_mutual(player, guid)) continue;
        send_friend_status(*other, online ? FriendStatus::FRIEND_ONLINE : FriendStatus::FRIEND_OFFLINE, player.guid(), player.name);
    }
}

// ------------------------------------------------------------- friends ---

void Social::handle_add_friend(Player& player, Packet& packet) {
    auto name = packet.payload.read_string(kMaxNameBytes);
    auto note = packet.payload.read_string(kMaxNoteBytes);
    if (!name || !note) return metrics().increment("social.malformed");
    if (utf8_length(*note) > kMaxNoteLength) {
        log_contact("add_friend", SocialResult::SOCIAL_INVALID, false);
        return send_result(player, SocialCommand::SOCIAL_CMD_ADD_FRIEND, SocialResult::SOCIAL_INVALID, *name);
    }
    auto& state = player.get_or_add<SocialState>();
    if (!state.friend_adds.allow(world_.now_ms(), settings_.friend_adds_per_minute, kMinuteMs)) {
        log_contact("add_friend", SocialResult::SOCIAL_THROTTLED, false);
        return send_result(player, SocialCommand::SOCIAL_CMD_ADD_FRIEND, SocialResult::SOCIAL_THROTTLED, *name);
    }
    const auto owner = player.guid();
    const std::string asked = *name;
    find_character(asked, owner, [this, owner, note = *note, asked](const CharacterRef& target) {
        CharacterRef ref = target;
        if (!ref.found) ref.name = asked;
        finish_add_friend(owner, note, ref);
    });
}

void Social::finish_add_friend(ObjectGuid owner, const std::string& note, const CharacterRef& target) {
    Player* player = world_.find_player(owner);
    if (!player) return;  // logged out while the database answered
    auto fail = [&](SocialResult result) {
        log_contact("add_friend", result, false);
        send_result(*player, SocialCommand::SOCIAL_CMD_ADD_FRIEND, result, target.name);
    };
    if (target.found && (target.guid == owner || target.account_id == player->account_id)) return fail(SocialResult::SOCIAL_SELF);  // R4
    // R2: missing and other faction get the very same answer.
    if (!target.found || target.faction != player->faction) return fail(SocialResult::SOCIAL_NOT_FOUND);

    auto& state = player->get_or_add<SocialState>();
    auto existing = state.contacts.find(target.guid);
    if (existing != state.contacts.end() && existing->second.is_friend) return fail(SocialResult::SOCIAL_ALREADY);
    std::size_t friends = 0;
    for (const auto& [guid, contact] : state.contacts) friends += contact.is_friend ? 1 : 0;
    if (friends >= settings_.max_friends) return fail(SocialResult::SOCIAL_LIST_FULL);  // R1

    Contact& contact = state.contacts[target.guid];
    contact.name = target.name;
    contact.is_friend = true;
    contact.ignored = false;  // R9
    contact.note = note;
    contact.reverse_friend = target.has_me_as_friend;
    persist_contact(owner, target.guid, &contact);

    const bool mutual = is_mutual(*player, target.guid);
    send_result(*player, SocialCommand::SOCIAL_CMD_ADD_FRIEND, SocialResult::SOCIAL_OK, target.name);
    send_friend_status(*player, FriendStatus::FRIEND_ADDED, target.guid, target.name);
    // The other side becomes mutual now: it starts seeing this player online.
    if (Player* other = world_.find_player(target.guid); other && mutual && !appears_offline(*player)) {
        send_friend_status(*other, FriendStatus::FRIEND_ONLINE, owner, player->name);
    }
    log_contact("add_friend", SocialResult::SOCIAL_OK, mutual);
}

void Social::handle_del_friend(Player& player, Packet& packet) {
    auto guid = packet.payload.read_u64();
    if (!guid) return metrics().increment("social.malformed");
    const ObjectGuid other{*guid};
    auto& state = player.get_or_add<SocialState>();
    auto it = state.contacts.find(other);
    if (it == state.contacts.end() || !it->second.is_friend) {
        log_contact("del_friend", SocialResult::SOCIAL_NOT_IN_LIST, false);
        return send_result(player, SocialCommand::SOCIAL_CMD_DEL_FRIEND, SocialResult::SOCIAL_NOT_IN_LIST);
    }
    const bool was_mutual = is_mutual(player, other);
    const std::string name = it->second.name;
    it->second.is_friend = false;
    it->second.note.clear();
    if (!it->second.ignored) state.contacts.erase(it);
    auto kept = state.contacts.find(other);
    persist_contact(player.guid(), other, kept == state.contacts.end() ? nullptr : &kept->second);

    send_result(player, SocialCommand::SOCIAL_CMD_DEL_FRIEND, SocialResult::SOCIAL_OK, name);
    send_friend_status(player, FriendStatus::FRIEND_REMOVED, other, name);
    if (Player* friend_player = world_.find_player(other); friend_player && was_mutual && !appears_offline(player)) {
        send_friend_status(*friend_player, FriendStatus::FRIEND_OFFLINE, player.guid(), player.name);  // no longer mutual
    }
    log_contact("del_friend", SocialResult::SOCIAL_OK, was_mutual);
}

// ------------------------------------------------------------- ignored ---

void Social::handle_add_ignore(Player& player, Packet& packet) {
    auto name = packet.payload.read_string(kMaxNameBytes);
    if (!name) return metrics().increment("social.malformed");
    const auto owner = player.guid();
    const std::string asked = *name;
    find_character(asked, owner, [this, owner, asked](const CharacterRef& target) {
        CharacterRef ref = target;
        if (!ref.found) ref.name = asked;
        finish_add_ignore(owner, ref);
    });
}

void Social::finish_add_ignore(ObjectGuid owner, const CharacterRef& target) {
    Player* player = world_.find_player(owner);
    if (!player) return;
    auto fail = [&](SocialResult result) {
        log_contact("add_ignore", result, false);
        send_result(*player, SocialCommand::SOCIAL_CMD_ADD_IGNORE, result, target.name);
    };
    if (target.found && (target.guid == owner || target.account_id == player->account_id)) return fail(SocialResult::SOCIAL_SELF);
    if (!target.found) return fail(SocialResult::SOCIAL_NOT_FOUND);  // R3: any faction

    auto& state = player->get_or_add<SocialState>();
    auto existing = state.contacts.find(target.guid);
    if (existing != state.contacts.end() && existing->second.ignored) return fail(SocialResult::SOCIAL_ALREADY);
    std::size_t ignores = 0;
    for (const auto& [guid, contact] : state.contacts) ignores += contact.ignored ? 1 : 0;
    if (ignores >= settings_.max_ignores) return fail(SocialResult::SOCIAL_LIST_FULL);

    const bool was_mutual = is_mutual(*player, target.guid);
    Contact& contact = state.contacts[target.guid];
    contact.name = target.name;
    contact.ignored = true;
    contact.is_friend = false;  // R9
    contact.note.clear();
    persist_contact(owner, target.guid, &contact);

    send_result(*player, SocialCommand::SOCIAL_CMD_ADD_IGNORE, SocialResult::SOCIAL_OK, target.name);
    send_friend_list(*player);
    if (Player* other = world_.find_player(target.guid); other && was_mutual && !appears_offline(*player)) {
        send_friend_status(*other, FriendStatus::FRIEND_OFFLINE, owner, player->name);
    }
    metrics().increment("social_ignores_total");  // a sudden rise may point at a harasser
    log_contact("add_ignore", SocialResult::SOCIAL_OK, false);
}

void Social::handle_del_ignore(Player& player, Packet& packet) {
    auto guid = packet.payload.read_u64();
    if (!guid) return metrics().increment("social.malformed");
    const ObjectGuid other{*guid};
    auto& state = player.get_or_add<SocialState>();
    auto it = state.contacts.find(other);
    if (it == state.contacts.end() || !it->second.ignored) {
        log_contact("del_ignore", SocialResult::SOCIAL_NOT_IN_LIST, false);
        return send_result(player, SocialCommand::SOCIAL_CMD_DEL_IGNORE, SocialResult::SOCIAL_NOT_IN_LIST);
    }
    const std::string name = it->second.name;
    it->second.ignored = false;
    if (!it->second.is_friend) state.contacts.erase(it);
    auto kept = state.contacts.find(other);
    persist_contact(player.guid(), other, kept == state.contacts.end() ? nullptr : &kept->second);
    send_result(player, SocialCommand::SOCIAL_CMD_DEL_IGNORE, SocialResult::SOCIAL_OK, name);
    send_friend_list(player);
    log_contact("del_ignore", SocialResult::SOCIAL_OK, false);
}

// R6: appear offline to every friend.
void Social::handle_appear_offline(Player& player, Packet& packet) {
    auto enabled = packet.payload.read_u8();
    if (!enabled) return metrics().increment("social.malformed");
    auto& state = player.get_or_add<SocialState>();
    const bool wanted = *enabled != 0;
    if (state.appear_offline != wanted) {
        if (wanted) notify_friends_presence(player, false);  // tell them while still visible
        state.appear_offline = wanted;
        if (!wanted) notify_friends_presence(player, true);
        persist_appear_offline(player.guid(), wanted);
    }
    send_appear_offline(player, wanted);
    send_result(player, SocialCommand::SOCIAL_CMD_APPEAR_OFFLINE, SocialResult::SOCIAL_OK);
}

// The client shows this option as a check box: it has to know how it is.
void Social::send_appear_offline(const Player& player, bool enabled) {
    ByteBuffer b;
    b.write_u8(enabled ? 1 : 0);
    world_.send_to(player, {Opcode::SMSG_APPEAR_OFFLINE, std::move(b)});
}

// --------------------------------------------------------- persistence ---

// Written at once, like character_social in WoW; the CharacterPart writes
// the whole list again on every save.
void Social::persist_contact(ObjectGuid owner, ObjectGuid other, const Contact* contact) {
    const auto owner_id = static_cast<std::int64_t>(owner.counter());
    const auto other_id = static_cast<std::int64_t>(other.counter());
    const int flags = contact ? (contact->is_friend ? 1 : 0) | (contact->ignored ? 2 : 0) : 0;
    const std::string note = contact ? contact->note : std::string();
    world_.characters_db().post([owner_id, other_id, flags, note](db::Database& db) {
        if (flags == 0) {
            db.prepare("DELETE FROM character_social WHERE character_guid = ?1 AND other_character_guid = ?2")
                .bind(1, owner_id)
                .bind(2, other_id)
                .run();
            return;
        }
        db.prepare(
              "INSERT INTO character_social (character_guid, other_character_guid, flags, note, created_at)"
              " VALUES (?1, ?2, ?3, ?4, ?5)"
              " ON CONFLICT(character_guid, other_character_guid) DO UPDATE SET flags = excluded.flags, note = excluded.note")
            .bind(1, owner_id)
            .bind(2, other_id)
            .bind(3, flags)
            .bind(4, note)
            .bind(5, db::unix_now())
            .run();
    });
}

void Social::persist_appear_offline(ObjectGuid owner, bool enabled) {
    const auto id = static_cast<std::int64_t>(owner.counter());
    world_.characters_db().post([id, enabled](db::Database& db) {
        db.prepare(
              "INSERT INTO character_social_settings (character_guid, appear_offline) VALUES (?1, ?2)"
              " ON CONFLICT(character_guid) DO UPDATE SET appear_offline = excluded.appear_offline")
            .bind(1, id)
            .bind(2, enabled ? 1 : 0)
            .run();
    });
}

void Social::log_contact(const char* action, SocialResult result, bool mutual) {
    log::info("social.contact_changed", {{"action", action}, {"result", result_name(result)}, {"mutual", mutual}});
}

}  // namespace tf::s15
