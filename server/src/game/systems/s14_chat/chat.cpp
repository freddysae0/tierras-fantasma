#include "game/systems/s14_chat/chat.hpp"

#include "common/db/database.hpp"
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s01_accounts.hpp"
#include "game/core/contracts/s07_death.hpp"
#include "game/core/contracts/s15_social.hpp"
#include "game/core/contracts/s17_zones.hpp"
#include "game/core/contracts/s19_moderation.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/systems/s14_chat/chat_text.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <memory>

namespace tf::s14 {

namespace {

constexpr std::size_t kMaxTextBytes = 4096;  // well above 255 characters of 4 bytes
constexpr std::size_t kMaxNameBytes = 64;

const char* restriction_name(ChatRestriction reason) {
    switch (reason) {
        case ChatRestriction::CHAT_RESTRICTED_MUTED: return "muted";
        case ChatRestriction::CHAT_RESTRICTED_THROTTLED: return "throttled";
        case ChatRestriction::CHAT_RESTRICTED_DUPLICATE: return "duplicate";
        case ChatRestriction::CHAT_RESTRICTED_FILTERED: return "filtered";
        case ChatRestriction::CHAT_RESTRICTED_TOO_LONG: return "too_long";
        case ChatRestriction::CHAT_RESTRICTED_NEW_CHARACTER: return "new_character";
        case ChatRestriction::CHAT_RESTRICTED_NOT_IN_TRADE_AREA: return "not_in_trade_area";
        case ChatRestriction::CHAT_RESTRICTED_READ_ONLY_CHANNEL: return "read_only_channel";
        case ChatRestriction::CHAT_RESTRICTED_INVALID_LINK: return "invalid_link";
        case ChatRestriction::CHAT_RESTRICTED_NO_REPLY_TARGET: return "no_reply_target";
        case ChatRestriction::CHAT_RESTRICTED_NOT_IN_GROUP: return "not_in_group";
        case ChatRestriction::CHAT_RESTRICTED_NOT_IN_GUILD: return "not_in_guild";
        case ChatRestriction::CHAT_RESTRICTED_UNAVAILABLE: return "unavailable";
        case ChatRestriction::CHAT_RESTRICTED_INVALID_TYPE: return "invalid_type";
    }
    return "unknown";
}

const char* length_bucket(std::size_t code_points) {
    if (code_points <= 20) return "0-20";
    if (code_points <= 80) return "21-80";
    return "81-255";
}

float squared_distance(const Position& a, const Position& b) {
    const float dx = a.x - b.x;
    const float dy = a.y - b.y;
    return dx * dx + dy * dy;
}

RateRule rate_from_config(const Config& config, const std::string& group, RateRule fallback) {
    RateRule rule;
    rule.max_messages = static_cast<std::uint32_t>(
        config.get_int("Chat.Rate." + group + ".Messages", static_cast<std::int64_t>(fallback.max_messages)));
    rule.window_ms = static_cast<std::uint64_t>(
        config.get_int("Chat.Rate." + group + ".WindowSeconds", static_cast<std::int64_t>(fallback.window_ms / 1000)) *
        1000);
    return rule;
}

}  // namespace

const char* chat_type_name(ChatMsgType type) {
    switch (type) {
        case ChatMsgType::CHAT_MSG_SAY: return "say";
        case ChatMsgType::CHAT_MSG_YELL: return "yell";
        case ChatMsgType::CHAT_MSG_EMOTE: return "emote";
        case ChatMsgType::CHAT_MSG_WHISPER: return "whisper";
        case ChatMsgType::CHAT_MSG_WHISPER_INFORM: return "whisper_inform";
        case ChatMsgType::CHAT_MSG_PARTY: return "party";
        case ChatMsgType::CHAT_MSG_GUILD: return "guild";
        case ChatMsgType::CHAT_MSG_FACTION: return "faction";
        case ChatMsgType::CHAT_MSG_CHANNEL: return "channel";
    }
    return "unknown";
}

ChatSettings ChatSettings::from_config(const Config& config) {
    ChatSettings s;
    s.max_length = static_cast<std::size_t>(config.get_int("Chat.MaxLength", 255));
    s.say_radius = static_cast<float>(config.get_int("Chat.SayRadius", 20));
    s.yell_radius = static_cast<float>(config.get_int("Chat.YellRadius", 80));
    s.local = rate_from_config(config, "Local", s.local);
    s.global = rate_from_config(config, "Global", s.global);
    s.whisper = rate_from_config(config, "Whisper", s.whisper);
    s.group = rate_from_config(config, "Group", s.group);
    s.duplicate_window_ms = static_cast<std::uint64_t>(config.get_int("Chat.DuplicateWindowSeconds", 30)) * 1000;
    s.moderation_log = config.get_bool("Chat.ModerationLog.Enabled", true);
    s.retention_days = config.get_int("Chat.ModerationLog.RetentionDays", 30);
    s.purge_interval_ms = static_cast<std::uint64_t>(config.get_int("Chat.ModerationLog.PurgeIntervalSeconds", 3600)) * 1000;
    return s;
}

Chat::Chat(World& world, ChatSettings settings, ChatContent content, std::uint64_t first_message_id)
    : world_(world), settings_(settings), content_(std::move(content)), next_message_id_(first_message_id) {}

// ------------------------------------------------------------- IChat ---

void Chat::send_system(Player& player, std::string_view text) {
    send_server_message(player, ServerMessageKind::SERVER_MSG_INFO, text);
}

void Chat::broadcast_system(std::string_view text, Faction faction) {
    world_.for_each_player([&](Player& p) {
        if (faction == Faction::none || p.faction == faction) send_server_message(p, ServerMessageKind::SERVER_MSG_ANNOUNCE, text);
    });
}

bool Chat::is_muted(const Player& player) const {
    const auto* accounts = world_.services().get<IAccounts>();
    return accounts && accounts->is_muted(player.account_id);
}

void Chat::send_defense(std::uint32_t zone_id, Faction faction, std::string_view text) {
    const auto* defense = find_channel(std::string_view("defense"));
    world_.for_each_player([&](Player& p) {
        if (p.faction != faction || zone_of(p) != zone_id || zone_id == 0) return;
        const auto* state = p.get<ChatState>();
        if (defense && state && state->left_channels.contains(defense->id)) return;
        send_server_message(p, ServerMessageKind::SERVER_MSG_DEFENSE, text);
    });
}

// Words of the game's content: no filter, no moderation log, no other tongue.
void Chat::creature_say(const Creature& creature, std::string_view name, std::string_view text, bool yell) {
    const float radius = yell ? settings_.yell_radius : settings_.say_radius;
    Packet packet{Opcode::SMSG_MESSAGECHAT, {}};
    packet.payload.write_u64(next_message_id_++);
    packet.payload.write_u8(static_cast<std::uint8_t>(yell ? ChatMsgType::CHAT_MSG_YELL : ChatMsgType::CHAT_MSG_SAY));
    packet.payload.write_u32(0);  // channel
    packet.payload.write_u64(creature.guid().raw);
    packet.payload.write_string(name);
    packet.payload.write_u8(0);  // sender_flags
    packet.payload.write_u8(0);  // language_garbled
    packet.payload.write_string(text);
    world_.for_each_player([&](Player& p) {
        if (p.position.map_id == creature.position.map_id && squared_distance(p.position, creature.position) <= radius * radius) {
            world_.send_to(p, packet);
        }
    });
}

// ----------------------------------------------------------- packets ---

void Chat::send_server_message(const Player& player, ServerMessageKind kind, std::string_view text) {
    Packet packet{Opcode::SMSG_SERVER_MESSAGE, {}};
    packet.payload.write_u8(static_cast<std::uint8_t>(kind));
    packet.payload.write_string(text);
    world_.send_to(player, std::move(packet));
}

void Chat::reject(Player& player, ChatMsgType type, ChatRestriction reason, std::uint32_t seconds_left) {
    Packet packet{Opcode::SMSG_CHAT_RESTRICTED, {}};
    packet.payload.write_u8(static_cast<std::uint8_t>(reason));
    packet.payload.write_u32(seconds_left);
    world_.send_to(player, std::move(packet));
    metrics().increment(std::string("chat.rejected.") + restriction_name(reason));
    log::debug("chat.message_rejected", {{"chat_type", chat_type_name(type)}, {"reason", restriction_name(reason)}});
}

void Chat::send_not_available(Player& player, const std::string& target_name) {
    Packet packet{Opcode::SMSG_CHAT_PLAYER_NOT_AVAILABLE, {}};
    packet.payload.write_string(target_name);
    world_.send_to(player, std::move(packet));
    metrics().increment("chat.rejected.player_not_available");
}

void Chat::send_channel_notify(Player& player, ChatChannelNotify notify, std::uint32_t channel_id, std::uint32_t zone_id) {
    Packet packet{Opcode::SMSG_CHANNEL_NOTIFY, {}};
    packet.payload.write_u8(static_cast<std::uint8_t>(notify));
    packet.payload.write_u32(channel_id);
    packet.payload.write_u32(zone_id);
    world_.send_to(player, std::move(packet));
}

// ----------------------------------------------------------- helpers ---

const ChannelTemplate* Chat::find_channel(std::uint32_t id) const {
    for (const auto& c : content_.channels) {
        if (c.id == id) return &c;
    }
    return nullptr;
}

const ChannelTemplate* Chat::find_channel(std::string_view code) const {
    for (const auto& c : content_.channels) {
        if (c.code == code) return &c;
    }
    return nullptr;
}

std::uint32_t Chat::zone_of(const Player& player) const {
    const auto* zones = world_.services().get<IZones>();
    if (!zones) return 0;
    const auto* zone = zones->zone_at(player.position);
    return zone ? zone->zone_id : 0;
}

bool Chat::in_own_capital(const Player& player) const {
    const auto* zones = world_.services().get<IZones>();
    if (!zones) return false;
    const auto* zone = zones->zone_at(player.position);
    return zone && zone->capital && zone->owner == player.faction;
}

bool Chat::ignores(const Player& receiver, const Player& sender) const {
    if (receiver.guid() == sender.guid()) return false;
    const auto* social = world_.services().get<ISocial>();
    return social && social->is_ignoring(receiver, sender);
}

RateWindow& Chat::window_for(ChatState& state, ChatMsgType type) {
    switch (type) {
        case ChatMsgType::CHAT_MSG_WHISPER: return state.whisper;
        case ChatMsgType::CHAT_MSG_PARTY:
        case ChatMsgType::CHAT_MSG_GUILD: return state.group;
        case ChatMsgType::CHAT_MSG_FACTION:
        case ChatMsgType::CHAT_MSG_CHANNEL: return state.global;
        default: return state.local;
    }
}

const RateRule& Chat::rule_for(ChatMsgType type) const {
    switch (type) {
        case ChatMsgType::CHAT_MSG_WHISPER: return settings_.whisper;
        case ChatMsgType::CHAT_MSG_PARTY:
        case ChatMsgType::CHAT_MSG_GUILD: return settings_.group;
        case ChatMsgType::CHAT_MSG_FACTION:
        case ChatMsgType::CHAT_MSG_CHANNEL: return settings_.global;
        default: return settings_.local;
    }
}

// ------------------------------------------------------ CMSG_MESSAGECHAT ---

void Chat::handle_message(Session& session, Packet& packet) {
    Player* sender = world_.player_of(session);
    if (!sender) return;
    const auto started = std::chrono::steady_clock::now();

    const auto raw_type = packet.payload.read_u8();
    const auto target_name = packet.payload.read_string(kMaxNameBytes);
    const auto channel_id = packet.payload.read_u32();
    const auto raw_text = packet.payload.read_string(kMaxTextBytes);
    if (!raw_type || !target_name || !channel_id || !raw_text) {
        metrics().increment("chat.malformed");
        log::warn("chat.malformed_packet", {{"session_id", session.id()}});
        return;
    }
    const auto type = static_cast<ChatMsgType>(*raw_type);
    if (*raw_type > static_cast<std::uint8_t>(ChatMsgType::CHAT_MSG_CHANNEL) ||
        type == ChatMsgType::CHAT_MSG_WHISPER_INFORM) {
        reject(*sender, ChatMsgType::CHAT_MSG_SAY, ChatRestriction::CHAT_RESTRICTED_INVALID_TYPE);
        return;
    }

    // R2-R3: clean first, then measure. Empty after cleaning: dropped silently.
    const auto clean = clean_text(*raw_text);
    if (!clean) {
        metrics().increment("chat.invalid_utf8");
        return;
    }
    if (clean->text.empty()) return;
    if (clean->code_points > settings_.max_length) {
        reject(*sender, type, ChatRestriction::CHAT_RESTRICTED_TOO_LONG);
        return;
    }

    // ".command": system 19 decides. Not a command -> normal chat.
    if (clean->text.front() == '.') {
        if (auto* commands = world_.services().get<ICommands>()) {
            CommandContext context;
            context.session = &session;
            context.player = sender;
            if (const auto* accounts = world_.services().get<IAccounts>()) {
                context.access_level = accounts->access_level(sender->account_id);
            }
            std::string output;
            if (commands->execute(clean->text, context, output)) {
                if (!output.empty()) send_server_message(*sender, ServerMessageKind::SERVER_MSG_COMMAND, output);
                return;
            }
        }
    }

    // R28-R29: mute, checked on every message (it expires without reconnecting).
    if (const auto* accounts = world_.services().get<IAccounts>(); accounts && accounts->is_muted(sender->account_id)) {
        const auto until = accounts->muted_until(sender->account_id);
        const auto left = until > db::unix_now() ? until - db::unix_now() : 0;
        reject(*sender, type, ChatRestriction::CHAT_RESTRICTED_MUTED, static_cast<std::uint32_t>(left));
        return;
    }

    // R24-R25: anti-flood and repetition, per sender.
    auto& state = sender->get_or_add<ChatState>();
    const auto now = world_.now_ms();
    std::string folded;
    for (const auto word : split_words(clean->text)) folded += fold_word(word) + " ";
    const auto text_hash = fnv1a(folded);
    if (state.duplicates.is_duplicate(text_hash, *raw_type, now, settings_.duplicate_window_ms)) {
        reject(*sender, type, ChatRestriction::CHAT_RESTRICTED_DUPLICATE);
        return;
    }
    if (const auto wait = window_for(state, type).try_take(now, rule_for(type))) {
        reject(*sender, type, ChatRestriction::CHAT_RESTRICTED_THROTTLED, *wait);
        return;
    }

    Route route_out;
    if (const auto failure = route(*sender, type, *target_name, *channel_id, route_out)) {
        if (failure->player_not_available) send_not_available(*sender, *target_name);
        if (failure->restriction) reject(*sender, type, *failure->restriction);
        if (failure->notify) send_channel_notify(*sender, *failure->notify, *channel_id, 0);
        return;
    }

    const auto filtered = content_.filter.apply(clean->text);
    if (filtered.result == FilterResult::blocked) {
        // R20: nobody gets it, the sender is not told which word; kept for moderation (R40).
        ++next_message_id_;  // the log row keeps its own id (next_message_id_ - 1)
        write_moderation_log(*sender, type, route_out, clean->text, filtered, 0);
        metrics().increment("chat.messages.filter.blocked");
        reject(*sender, type, ChatRestriction::CHAT_RESTRICTED_FILTERED);
        return;
    }
    state.duplicates.remember(text_hash, *raw_type, now);
    deliver(*sender, type, route_out, clean->text, filtered, started);
}

std::optional<Chat::RouteFailure> Chat::route(Player& sender, ChatMsgType type, const std::string& target_name,
                                              std::uint32_t channel_id, Route& out) {
    switch (type) {
        case ChatMsgType::CHAT_MSG_SAY:
        case ChatMsgType::CHAT_MSG_YELL:
        case ChatMsgType::CHAT_MSG_EMOTE: {
            // R4-R6: same map, euclidean distance on the server's positions.
            const float radius = type == ChatMsgType::CHAT_MSG_YELL ? settings_.yell_radius : settings_.say_radius;
            out.other_faction_garbled = true;
            auto* visibility = world_.services().get<IVisibility>();
            if (!visibility) return std::nullopt;
            const auto* death = world_.services().get<IDeath>();
            for (Player* p : visibility->players_near(sender.position, radius)) {
                if (death && death->is_hidden_from(sender, *p)) continue;  // 07, R6
                if (p->position.map_id == sender.position.map_id &&
                    squared_distance(p->position, sender.position) <= radius * radius) {
                    out.recipients.push_back(p);
                }
            }
            return std::nullopt;
        }
        case ChatMsgType::CHAT_MSG_WHISPER:
            return route_whisper(sender, target_name, out);
        case ChatMsgType::CHAT_MSG_PARTY:
        case ChatMsgType::CHAT_MSG_GUILD: {
            const auto* social = world_.services().get<ISocial>();
            if (!social) return RouteFailure{ChatRestriction::CHAT_RESTRICTED_UNAVAILABLE, {}, false};
            const bool party = type == ChatMsgType::CHAT_MSG_PARTY;
            const auto id = party ? social->group_id(sender) : social->guild_id(sender);
            if (id == 0) {
                return RouteFailure{party ? ChatRestriction::CHAT_RESTRICTED_NOT_IN_GROUP
                                          : ChatRestriction::CHAT_RESTRICTED_NOT_IN_GUILD,
                                    {}, false};
            }
            for (const auto guid : party ? social->group_members(id) : social->guild_members(id)) {
                if (Player* p = world_.find_player(guid)) out.recipients.push_back(p);
            }
            return std::nullopt;
        }
        case ChatMsgType::CHAT_MSG_FACTION:
            // R12: the whole faction in the realm.
            world_.for_each_player([&](Player& p) {
                if (p.faction == sender.faction) out.recipients.push_back(&p);
            });
            return std::nullopt;
        case ChatMsgType::CHAT_MSG_CHANNEL:
            return route_channel(sender, channel_id, out);
        case ChatMsgType::CHAT_MSG_WHISPER_INFORM:
            break;
    }
    return RouteFailure{ChatRestriction::CHAT_RESTRICTED_INVALID_TYPE, {}, false};
}

std::optional<Chat::RouteFailure> Chat::route_whisper(Player& sender, const std::string& target_name, Route& out) {
    const RouteFailure not_available{{}, {}, true};
    Player* target = nullptr;
    if (target_name.empty()) {  // R11: reply to the last one who whispered us
        const auto* state = sender.get<ChatState>();
        if (!state || state->reply_to.empty()) return RouteFailure{ChatRestriction::CHAT_RESTRICTED_NO_REPLY_TARGET, {}, false};
        target = world_.find_player(state->reply_to);
    } else {
        target = world_.find_player_by_name(target_name);
    }
    // R9: missing, offline, other faction, ignoring or protected: all the same answer.
    if (!target || target->faction != sender.faction) return not_available;
    const auto* social = world_.services().get<ISocial>();
    if (social && social->is_ignoring(*target, sender)) return not_available;
    if (const auto* accounts = world_.services().get<IAccounts>(); accounts && accounts->is_protected(target->account_id)) {
        // R44 / B3: protected accounts only hear mutual friends, group and guild.
        if (!social) return not_available;
        const bool mutual_friends = social->are_friends(*target, sender) && social->are_friends(sender, *target);
        const auto group = social->group_id(sender);
        const auto guild = social->guild_id(sender);
        const bool same_group = group != 0 && group == social->group_id(*target);
        const bool same_guild = guild != 0 && guild == social->guild_id(*target);
        if (!mutual_friends && !same_group && !same_guild) return not_available;
    }
    out.whisper_target = target;
    out.recipients.push_back(target);
    return std::nullopt;
}

std::optional<Chat::RouteFailure> Chat::route_channel(Player& sender, std::uint32_t channel_id, Route& out) {
    const auto* channel = find_channel(channel_id);
    if (!channel) return RouteFailure{{}, ChatChannelNotify::CHANNEL_UNKNOWN, false};
    const auto* state = sender.get<ChatState>();
    if (state && state->left_channels.contains(channel->id)) return RouteFailure{{}, ChatChannelNotify::CHANNEL_NOT_MEMBER, false};
    if (!channel->players_can_write) return RouteFailure{ChatRestriction::CHAT_RESTRICTED_READ_ONLY_CHANNEL, {}, false};
    out.channel_id = channel->id;

    const auto listens = [&](const Player& p) {
        if (p.faction != sender.faction) return false;
        const auto* s = p.get<ChatState>();
        return !(s && s->left_channels.contains(channel->id));
    };
    switch (channel->scope) {
        case ChannelScope::zone: {  // R13: same faction, same zone (needs 17)
            out.zone_id = zone_of(sender);
            if (out.zone_id == 0) return RouteFailure{ChatRestriction::CHAT_RESTRICTED_UNAVAILABLE, {}, false};
            world_.for_each_player([&](Player& p) {
                if (listens(p) && zone_of(p) == out.zone_id) out.recipients.push_back(&p);
            });
            break;
        }
        case ChannelScope::capitals:  // R14: only inside capitals of your faction, joined between them
            if (!world_.services().get<IZones>()) return RouteFailure{ChatRestriction::CHAT_RESTRICTED_UNAVAILABLE, {}, false};
            if (!in_own_capital(sender)) return RouteFailure{ChatRestriction::CHAT_RESTRICTED_NOT_IN_TRADE_AREA, {}, false};
            world_.for_each_player([&](Player& p) {
                if (listens(p) && in_own_capital(p)) out.recipients.push_back(&p);
            });
            break;
        case ChannelScope::faction:
            world_.for_each_player([&](Player& p) {
                if (listens(p)) out.recipients.push_back(&p);
            });
            break;
    }
    return std::nullopt;
}

void Chat::deliver(Player& sender, ChatMsgType type, const Route& route, const std::string& original,
                   const FilterOutcome& filtered, std::chrono::steady_clock::time_point started) {
    const std::uint64_t message_id = next_message_id_++;
    const auto make_packet = [&](ChatMsgType packet_type, const Player& who, bool garbled, const std::string& text) {
        Packet packet{Opcode::SMSG_MESSAGECHAT, {}};
        packet.payload.write_u64(message_id);
        packet.payload.write_u8(static_cast<std::uint8_t>(packet_type));
        packet.payload.write_u32(route.channel_id);
        packet.payload.write_u64(who.guid().raw);
        packet.payload.write_string(who.name);  // R47: always the server's name
        packet.payload.write_u8(0);             // sender_flags: GM mark reserved (R45)
        packet.payload.write_u8(garbled ? 1 : 0);
        packet.payload.write_string(text);
        return packet;
    };

    // R7-R8: computed once; the original never reaches the other faction.
    std::string garbled_text;
    std::size_t delivered = 0;
    std::size_t garbled_count = 0;
    for (Player* receiver : route.recipients) {
        if (ignores(*receiver, sender)) continue;  // R17/R30: silently, the sender never knows
        const bool garble = route.other_faction_garbled && receiver->faction != sender.faction &&
                            receiver->faction != Faction::none && sender.faction != Faction::none;
        if (garble && garbled_text.empty()) {
            garbled_text = type == ChatMsgType::CHAT_MSG_EMOTE ? content_.emote_garbled_text
                                                               : content_.language.garble(sender.faction, filtered.text);
        }
        world_.send_to(*receiver, make_packet(type, sender, garble, garble ? garbled_text : filtered.text));
        ++delivered;
        if (garble) ++garbled_count;
    }

    if (route.whisper_target) {
        // R10: the sender gets a copy with the same message_id, from the target.
        world_.send_to(sender, make_packet(ChatMsgType::CHAT_MSG_WHISPER_INFORM, *route.whisper_target, false, filtered.text));
        auto& target_state = route.whisper_target->get_or_add<ChatState>();
        target_state.reply_to = sender.guid();
        target_state.reply_name = sender.name;
    }

    write_moderation_log(sender, type, route, original, filtered, delivered);
    world_.events().publish(ChatMessageSent{sender.guid(), static_cast<std::uint8_t>(type)});

    // R42 and the observability rules: no text, no names, no ids.
    const auto duration_us =
        std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - started).count();
    const auto* channel = find_channel(route.channel_id);
    metrics().increment(std::string("chat.messages.") + chat_type_name(type));
    metrics().increment(std::string("chat.messages.filter.") + filter_result_name(filtered.result));
    log::debug("chat.message_accepted", {{"chat_type", chat_type_name(type)},
                                         {"channel_code", channel ? channel->code : std::string()},
                                         {"length_bucket", length_bucket(code_point_count(original))},
                                         {"filter_result", filter_result_name(filtered.result)},
                                         {"recipient_count", delivered},
                                         {"garbled_recipients", garbled_count},
                                         {"duration_us", static_cast<std::int64_t>(duration_us)}});
}

// ------------------------------------------------- moderation log (R40) ---

void Chat::write_moderation_log(const Player& sender, ChatMsgType type, const Route& route, const std::string& original,
                                const FilterOutcome& filtered, std::size_t recipients) {
    if (!settings_.moderation_log) return;
    struct Row {
        std::int64_t message_id, sent_at, chat_type, channel_id, zone_id, sender_guid, account_id, target_guid;
        std::string original, delivered;
        int filter_result;
        std::int64_t recipients;
    };
    Row row{static_cast<std::int64_t>(next_message_id_ - 1),
            db::unix_now(),
            static_cast<std::int64_t>(type),
            route.channel_id,
            route.zone_id,
            static_cast<std::int64_t>(sender.guid().counter()),
            sender.account_id,
            route.whisper_target ? static_cast<std::int64_t>(route.whisper_target->guid().counter()) : 0,
            original,
            filtered.text,
            static_cast<int>(filtered.result),
            static_cast<std::int64_t>(recipients)};
    world_.characters_db().post([row](db::Database& db) {
        auto insert = db.prepare(
            "INSERT INTO chat_moderation_log (message_id, sent_at, chat_type, channel_id, zone_id, sender_character_guid,"
            " sender_account_id, target_character_guid, text_original, text_delivered, filter_result, recipient_count)"
            " VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12)");
        insert.bind(1, row.message_id).bind(2, row.sent_at).bind(3, row.chat_type);
        if (row.channel_id) insert.bind(4, row.channel_id); else insert.bind_null(4);
        if (row.zone_id) insert.bind(5, row.zone_id); else insert.bind_null(5);
        insert.bind(6, row.sender_guid).bind(7, row.account_id);
        if (row.target_guid) insert.bind(8, row.target_guid); else insert.bind_null(8);
        insert.bind(9, std::string_view(row.original));
        if (row.filter_result == static_cast<int>(FilterResult::blocked)) insert.bind_null(10);
        else insert.bind(10, std::string_view(row.delivered));
        insert.bind(11, row.filter_result).bind(12, row.recipients);
        insert.run();
    });
}

void Chat::purge_moderation_log() {
    const auto now = db::unix_now();
    const auto cutoff = now - settings_.retention_days * 86'400;
    auto deleted = std::make_shared<int>(0);
    world_.characters_db().post(
        [now, cutoff, deleted](db::Database& db) {
            db.prepare("DELETE FROM chat_moderation_log WHERE sent_at < ?1 AND (hold_until IS NULL OR hold_until < ?2)")
                .bind(1, cutoff)
                .bind(2, now)
                .run();
            *deleted = db.changes();
        },
        [deleted] { log::info("chat.moderation_log_purged", {{"rows_deleted", *deleted}}); });
}

void Chat::update(std::chrono::milliseconds elapsed) {
    if (!settings_.moderation_log || settings_.purge_interval_ms == 0) return;
    purge_elapsed_ms_ += static_cast<std::uint64_t>(elapsed.count());
    if (purge_elapsed_ms_ >= settings_.purge_interval_ms) {
        purge_elapsed_ms_ = 0;
        purge_moderation_log();
    }
}

// ------------------------------------------------------------ channels ---

void Chat::handle_join_channel(Session& session, Packet& packet) {
    Player* player = world_.player_of(session);
    const auto id = packet.payload.read_u32();
    if (!player || !id) return;
    if (!find_channel(*id)) {
        send_channel_notify(*player, ChatChannelNotify::CHANNEL_UNKNOWN, *id, 0);
        return;
    }
    player->get_or_add<ChatState>().left_channels.erase(*id);
    send_channel_notify(*player, ChatChannelNotify::CHANNEL_JOINED, *id, zone_of(*player));
}

void Chat::handle_leave_channel(Session& session, Packet& packet) {
    Player* player = world_.player_of(session);
    const auto id = packet.payload.read_u32();
    if (!player || !id) return;
    if (!find_channel(*id)) {
        send_channel_notify(*player, ChatChannelNotify::CHANNEL_UNKNOWN, *id, 0);
        return;
    }
    player->get_or_add<ChatState>().left_channels.insert(*id);
    send_channel_notify(*player, ChatChannelNotify::CHANNEL_LEFT, *id, 0);
}

void Chat::on_entered_world(const PlayerEnteredWorld& event) {
    Player* player = world_.find_player(event.player);
    if (!player) return;
    const auto& state = player->get_or_add<ChatState>();
    const auto zone = zone_of(*player);
    for (const auto& channel : content_.channels) {
        if (!state.left_channels.contains(channel.id)) {
            send_channel_notify(*player, ChatChannelNotify::CHANNEL_JOINED, channel.id,
                                channel.scope == ChannelScope::zone ? zone : 0);
        }
    }
}

void Chat::on_zone_changed(const ZoneChanged& event) {
    // R13: the zone channels follow the player (left channels stay left).
    Player* player = world_.find_player(event.player);
    if (!player) return;
    const auto* state = player->get<ChatState>();
    for (const auto& channel : content_.channels) {
        if (channel.scope != ChannelScope::zone) continue;
        if (state && state->left_channels.contains(channel.id)) continue;
        send_channel_notify(*player, ChatChannelNotify::CHANNEL_ZONE_CHANGED, channel.id, event.new_zone);
    }
}

}  // namespace tf::s14
