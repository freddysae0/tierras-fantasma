// System 14 · Chat (docs/sistemas/14-chat.md).
//
// install(): loads the filter, the channels and the faction languages from
// server/data/s14_chat/ (a bad file aborts startup), provides IChat, registers
// the chat opcodes and listens to world entry and zone changes.
#include "common/db/database.hpp"
#include "common/log.hpp"
#include "game/core/content_schema.hpp"
#include "game/core/system.hpp"
#include "game/systems/s14_chat/chat.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <memory>

namespace tf::systems {

namespace {

using s14::Chat;
using s14::ChatContent;

std::optional<nlohmann::json> load_records(World& world, const std::string& path, const std::vector<FieldRule>& rules,
                                           const std::string& unique_key = "id") {
    auto records = world.content().load(path);
    if (!records || !check_records(world.content(), *records, rules, path, unique_key)) return std::nullopt;
    return records;
}

bool load_content(World& world, ChatContent& content) {
    bool ok = true;

    const auto rules = load_records(world, "s14_chat/filter_rules.json",
                                    {{"id", FieldType::unsigned_integer},
                                     {"pattern", FieldType::string},
                                     {"match_mode", FieldType::string},
                                     {"category", FieldType::string},
                                     {"action", FieldType::string},
                                     {"severity", FieldType::unsigned_integer, false},
                                     {"enabled", FieldType::boolean, false}});
    if (!rules) return false;
    for (const auto& r : *rules) {
        if (!r.value("enabled", true)) continue;
        if (!content.filter.add_rule(r["id"].get<std::uint32_t>(), r["pattern"].get<std::string>(),
                                     r["match_mode"].get<std::string>(), r["action"].get<std::string>(),
                                     r["category"].get<std::string>())) {
            world.content().add_error("s14_chat/filter_rules.json: invalid rule " + std::to_string(r["id"].get<std::uint32_t>()));
            ok = false;
        }
    }

    const auto allowed = load_records(world, "s14_chat/filter_allow.json",
                                      {{"id", FieldType::unsigned_integer}, {"pattern", FieldType::string}});
    if (!allowed) return false;
    for (const auto& a : *allowed) content.filter.add_allowed(a["pattern"].get<std::string>());

    const auto tlds = load_records(world, "s14_chat/url_tlds.json", {{"tld", FieldType::string}}, "tld");
    if (!tlds) return false;
    for (const auto& t : *tlds) content.filter.add_tld(t["tld"].get<std::string>());

    const auto words = load_records(world, "s14_chat/language_words.json",
                                    {{"id", FieldType::unsigned_integer},
                                     {"faction_id", FieldType::unsigned_integer},
                                     {"syllable_count", FieldType::unsigned_integer},
                                     {"word", FieldType::string}});
    if (!words) return false;
    for (const auto& w : *words) {
        const auto faction = w["faction_id"].get<std::uint32_t>();
        if (faction != 1 && faction != 2) {
            world.content().add_error("s14_chat/language_words.json: unknown faction_id " + std::to_string(faction));
            ok = false;
            continue;
        }
        content.language.add_word(static_cast<Faction>(faction), w["syllable_count"].get<std::uint8_t>(),
                                  w["word"].get<std::string>());
    }
    for (const auto faction : {Faction::seal, Faction::veil}) {
        if (!content.language.has_language(faction)) {
            world.content().add_error("s14_chat/language_words.json: a faction has no words (R8)");
            ok = false;
        }
    }

    const auto channels = load_records(world, "s14_chat/channels.json",
                                       {{"id", FieldType::unsigned_integer},
                                        {"code", FieldType::string},
                                        {"name", FieldType::string},
                                        {"scope", FieldType::string},
                                        {"players_can_write", FieldType::boolean}});
    if (!channels) return false;
    for (const auto& c : *channels) {
        s14::ChannelTemplate channel;
        channel.id = c["id"].get<std::uint32_t>();
        channel.code = c["code"].get<std::string>();
        channel.name = c["name"].get<std::string>();
        channel.players_can_write = c["players_can_write"].get<bool>();
        const auto scope = c["scope"].get<std::string>();
        if (scope == "zone") channel.scope = s14::ChannelScope::zone;
        else if (scope == "capitals") channel.scope = s14::ChannelScope::capitals;
        else if (scope == "faction") channel.scope = s14::ChannelScope::faction;
        else {
            world.content().add_error("s14_chat/channels.json: unknown scope " + scope);
            ok = false;
        }
        content.channels.push_back(std::move(channel));
    }

    const auto texts = load_records(world, "s14_chat/texts.json", {{"id", FieldType::string}, {"text", FieldType::string}});
    if (!texts) return false;
    for (const auto& t : *texts) {
        if (t["id"] == "emote_garbled") content.emote_garbled_text = t["text"].get<std::string>();
    }
    if (content.emote_garbled_text.empty()) {
        world.content().add_error("s14_chat/texts.json: missing emote_garbled");
        ok = false;
    }
    return ok;
}

// R36: ids grow across restarts. The time part keeps them unique even if the
// moderation log was purged; the table part covers clock changes.
std::uint64_t first_message_id(World& world) {
    std::int64_t from_table = 0;
    auto max = world.characters_db().startup_connection().prepare("SELECT COALESCE(MAX(message_id), 0) FROM chat_moderation_log");
    if (max.step()) from_table = max.column_int(0);
    const auto from_clock = db::unix_now() << 20;  // about a million messages per second of headroom
    return static_cast<std::uint64_t>(std::max(from_table, from_clock)) + 1;
}

class ChatSystem final : public System {
public:
    std::string_view name() const override { return "s14_chat"; }

    bool install(World& world) override {
        ChatContent content;
        if (!load_content(world, content)) {
            log::error("chat.content_invalid", {});
            return false;
        }
        const auto settings = s14::ChatSettings::from_config(world.config());
        chat_ = std::make_shared<Chat>(world, settings, std::move(content), first_message_id(world));
        world.services().provide<IChat>(chat_);

        auto chat = chat_;
        world.opcodes().add(Opcode::CMSG_MESSAGECHAT, SessionState::in_world,
                            [chat](Session& s, Packet& p) { chat->handle_message(s, p); });
        world.opcodes().add(Opcode::CMSG_JOIN_CHANNEL, SessionState::in_world,
                            [chat](Session& s, Packet& p) { chat->handle_join_channel(s, p); });
        world.opcodes().add(Opcode::CMSG_LEAVE_CHANNEL, SessionState::in_world,
                            [chat](Session& s, Packet& p) { chat->handle_leave_channel(s, p); });
        world.events().subscribe<PlayerEnteredWorld>([chat](const PlayerEnteredWorld& e) { chat->on_entered_world(e); });
        world.events().subscribe<ZoneChanged>([chat](const ZoneChanged& e) { chat->on_zone_changed(e); });
        return true;
    }

    void update(World& /*world*/, std::chrono::milliseconds elapsed) override { chat_->update(elapsed); }

private:
    std::shared_ptr<Chat> chat_;
};

}  // namespace

std::unique_ptr<System> make_s14_chat() { return std::make_unique<ChatSystem>(); }

}  // namespace tf::systems
