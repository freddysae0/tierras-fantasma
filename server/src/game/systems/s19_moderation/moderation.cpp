// Registry of commands, execution, permissions, audit and the helpers the
// commands and tickets share. See moderation.hpp.
#include "game/systems/s19_moderation/moderation.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s01_accounts.hpp"
#include "game/core/contracts/s17_zones.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/core/contracts/s25_dungeons.hpp"
#include "game/systems/s19_moderation/text_utils.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <iostream>

namespace tf::moderation {

namespace {

std::string lower_ascii(std::string_view s) {
    std::string out(s);
    std::transform(out.begin(), out.end(), out.begin(),
                   [](unsigned char c) { return static_cast<char>(c < 0x80 ? std::tolower(c) : c); });
    return out;
}

bool parse_categories(const nlohmann::json& list, std::vector<TicketCategory>& out) {
    if (!list.is_array() || list.empty()) return false;
    for (const auto& c : list) {
        TicketCategory category;
        category.code = c.value("code", std::string());
        category.priority = static_cast<std::uint8_t>(c.value("priority", 0));
        category.retention_days = c.value("retention_days_after_close", 90u);
        category.child_safety = c.value("child_safety", false);
        if (category.code.empty()) return false;
        out.push_back(std::move(category));
    }
    return true;
}

}  // namespace

Moderation::Moderation(World& world) : world_(world) {}

// ------------------------------------------------------------------ load ---

bool Moderation::load(std::string& error) {
    start_unix_ = db::unix_now();
    auto rules = world_.content().load("s19_moderation/moderation.json");
    auto commands = world_.content().load("s19_moderation/commands.json");
    auto texts = world_.content().load("s19_moderation/texts.json");
    if (!rules || !commands || !texts) {
        error = "missing s19_moderation data files";
        return false;
    }
    texts_ = std::move(*texts);

    try {
        if (!parse_categories((*rules)["ticket_categories"], rules_.ticket_categories) ||
            !parse_categories((*rules)["report_categories"], rules_.report_categories)) {
            error = "invalid ticket or report categories";
            return false;
        }
        const auto& t = (*rules)["tickets"];
        rules_.ticket_min_text = t.value("min_text", rules_.ticket_min_text);
        rules_.ticket_max_text = t.value("max_text", rules_.ticket_max_text);
        rules_.tickets_per_account_per_day = t.value("per_account_per_day", rules_.tickets_per_account_per_day);
        rules_.status_request_seconds = t.value("status_request_seconds", rules_.status_request_seconds);
        rules_.evidence_days = t.value("child_safety_evidence_days", rules_.evidence_days);
        rules_.unassigned_alert_minutes = t.value("child_safety_unassigned_alert_minutes", rules_.unassigned_alert_minutes);
        const auto& r = (*rules)["reports"];
        rules_.reports_per_hour = r.value("per_hour", rules_.reports_per_hour);
        rules_.report_max_comment = r.value("max_comment", rules_.report_max_comment);
        rules_.report_duplicate_minutes = r.value("duplicate_window_minutes", rules_.report_duplicate_minutes);
        const auto& c = (*rules)["commands"];
        rules_.min_reason = c.value("min_reason", rules_.min_reason);
        rules_.summon_expires_seconds = c.value("summon_expires_seconds", rules_.summon_expires_seconds);
        const auto& ladder = (*rules)["sanction_ladder"];
        rules_.ladder_window_days = ladder.value("window_days", rules_.ladder_window_days);
        for (const auto& step : ladder["steps"]) rules_.ladder_names.push_back(step.value("name", std::string()));

        for (const auto& command : (*commands)["commands"]) {
            const std::string name = command.at("name").get<std::string>();
            command_data_[name] = command;
            for (const auto& alias : command.value("aliases", nlohmann::json::array())) {
                aliases_[lower_ascii(alias.get<std::string>())] = name;
            }
        }
    } catch (const std::exception& e) {
        error = std::string("invalid s19_moderation data: ") + e.what();
        return false;
    }

    // Permission catalogue of 01 (auth.access_permission), with each level's
    // defaults; a level includes every lower level (01 R37).
    auto& auth = world_.auth_db().startup_connection();
    auto names = auth.prepare("SELECT name FROM access_permission");
    while (names.step()) permission_catalog_.insert(names.column_text(0));
    auto levels = auth.prepare(
        "SELECT p.name, l.access_level FROM access_level_permission l JOIN access_permission p ON p.id = l.permission_id");
    while (levels.step()) {
        const auto from = static_cast<std::uint8_t>(levels.column_int(1));
        for (std::uint8_t level = from; level < kConsoleAccessLevel; ++level) {
            level_permissions_[level].insert(levels.column_text(0));
        }
    }

    // Tickets still alive: open, or answered with the answer not delivered yet.
    auto& chars = world_.characters_db().startup_connection();
    auto max_id = chars.prepare("SELECT COALESCE(MAX(id), 0) FROM gm_ticket");
    if (max_id.step()) next_ticket_id_ = static_cast<std::uint32_t>(max_id.column_int(0)) + 1;
    auto rows = chars.prepare(
        "SELECT id, character_guid, account_id, category, priority, text, map_id, pos_x, pos_y, status,"
        " COALESCE(assigned_to_account_id, 0), COALESCE(gm_response, ''), response_delivered,"
        " COALESCE(internal_comment, ''), need_more_help, view_count, created_at, updated_at,"
        " COALESCE(closed_at, 0), COALESCE(first_response_at, 0), COALESCE(hold_evidence_until, 0), opened_by_system"
        " FROM gm_ticket WHERE status <> 4 OR (gm_response IS NOT NULL AND response_delivered = 0)");
    while (rows.step()) {
        Ticket t;
        t.id = static_cast<std::uint32_t>(rows.column_int(0));
        t.character_guid = ObjectGuid::make(GuidType::player, static_cast<std::uint64_t>(rows.column_int(1))).raw;
        t.account_id = static_cast<std::uint32_t>(rows.column_int(2));
        const auto code = rows.column_text(3);
        for (std::size_t i = 0; i < rules_.ticket_categories.size(); ++i) {
            if (rules_.ticket_categories[i].code == code) t.category = static_cast<std::uint8_t>(i);
        }
        t.priority = static_cast<std::uint8_t>(rows.column_int(4));
        t.text = rows.column_text(5);
        t.position.map_id = static_cast<std::uint32_t>(rows.column_int(6));
        t.position.x = static_cast<float>(rows.column_double(7));
        t.position.y = static_cast<float>(rows.column_double(8));
        t.status = static_cast<TicketStatus>(rows.column_int(9));
        t.assigned_to = static_cast<std::uint32_t>(rows.column_int(10));
        t.response = rows.column_text(11);
        t.response_delivered = rows.column_int(12) != 0;
        t.internal_comment = rows.column_text(13);
        t.need_more_help = rows.column_int(14) != 0;
        t.view_count = static_cast<std::uint32_t>(rows.column_int(15));
        t.created_at = rows.column_int(16);
        t.updated_at = rows.column_int(17);
        t.closed_at = rows.column_int(18);
        t.first_response_at = rows.column_int(19);
        t.hold_evidence_until = rows.column_int(20);
        t.opened_by_system = rows.column_int(21) != 0;
        tickets_[t.id] = std::move(t);
    }
    auto today = chars.prepare("SELECT account_id, created_at FROM gm_ticket WHERE created_at >= ?1 ORDER BY created_at");
    today.bind(1, start_unix_ - 86400);
    while (today.step()) {
        tickets_by_account_today_[static_cast<std::uint32_t>(today.column_int(0))].push_back(today.column_int(1));
    }
    return true;
}

// -------------------------------------------------------------- registry ---

void Moderation::register_command(std::string name, std::string permission, std::uint8_t min_access_level,
                                  std::string help, CommandHandler handler) {
    CommandInfo info{name, std::move(permission), min_access_level, std::move(help), false, std::move(handler)};
    // The data wins (R2): permission, level, help and reason can change without recompiling.
    if (auto it = command_data_.find(name); it != command_data_.end()) {
        const auto& data = it->second;
        info.permission = data.value("permission", info.permission);
        info.min_level = static_cast<std::uint8_t>(data.value("level", static_cast<int>(info.min_level)));
        info.help = data.value("help", info.help);
        info.requires_reason = data.value("requires_reason", false);
    }
    if (info.min_level == 0) info.min_level = 1;  // players never run commands (R1)
    commands_[lower_ascii(name)] = std::move(info);
}

const CommandInfo* Moderation::find_command(const std::vector<std::string>& words, std::size_t& used) const {
    auto lookup = [this](const std::string& key) -> const CommandInfo* {
        if (auto it = commands_.find(key); it != commands_.end()) return &it->second;
        if (auto alias = aliases_.find(key); alias != aliases_.end()) {
            if (auto it = commands_.find(lower_ascii(alias->second)); it != commands_.end()) return &it->second;
        }
        return nullptr;
    };
    if (words.size() >= 2) {
        if (const auto* command = lookup(lower_ascii(words[0]) + " " + lower_ascii(words[1]))) {
            used = 2;
            return command;
        }
    }
    if (!words.empty()) {
        if (const auto* command = lookup(lower_ascii(words[0]))) {
            used = 1;
            return command;
        }
    }
    return nullptr;
}

bool Moderation::has_permission(std::uint8_t access_level, std::string_view permission) const {
    if (access_level >= kConsoleAccessLevel) return true;
    auto it = level_permissions_.find(access_level);
    return it != level_permissions_.end() && it->second.contains(permission);
}

std::uint8_t Moderation::level_of(const Session& session) const {
    if (auto* accounts = world_.services().get<IAccounts>()) return accounts->access_level(session.account_id());
    return session.access_level();
}

std::uint8_t Moderation::level_of(const Player& player) const {
    if (auto* accounts = world_.services().get<IAccounts>()) return accounts->access_level(player.account_id);
    if (const Session* session = world_.find_session(player.session_id)) return session->access_level();
    return 0;
}

bool Moderation::allowed(const CommandContext& context, const CommandInfo& command) const {
    if (!context.session) return true;  // the console is whoever owns the machine
    if (context.access_level == 0) return false;
    if (!permission_catalog_.contains(command.permission)) return context.access_level >= command.min_level;
    if (auto* accounts = world_.services().get<IAccounts>()) {
        return accounts->has_permission(context.session->account_id(), command.permission);
    }
    return has_permission(context.access_level, command.permission);
}

// ------------------------------------------------------------- execution ---

bool Moderation::execute(std::string_view line, CommandContext& context, std::string& output) {
    std::string_view rest = trim(line);
    const bool console = context.session == nullptr;
    if (!console && (rest.empty() || rest.front() != '.')) return false;
    if (!rest.empty() && rest.front() == '.') rest.remove_prefix(1);

    context.access_level = console ? kConsoleAccessLevel : level_of(*context.session);
    if (context.access_level == 0) return false;  // R1: plain chat, commands stay hidden
    auto words = split_words(rest);
    if (words.empty()) return false;

    const std::uint32_t actor = console ? 0 : context.session->account_id();
    const std::uint64_t session_id = console ? 0 : context.session->id();
    std::size_t used = 0;
    const CommandInfo* command = find_command(words, used);

    if (!command || !allowed(context, *command)) {
        // R4: the same answer as a command that does not exist, and an audit row.
        output = text("cmd.unknown");
        metrics().increment("gm_commands_denied_total");
        audit(actor, command ? command->permission : "unknown", 0, 0, false,
              {{"command", command ? command->name : lower_ascii(words[0])}, {"result", "denied"}});
        log::info("gm.command", {{"command", command ? command->name : "unknown"},
                                 {"actor_level", static_cast<int>(context.access_level)},
                                 {"result", "denied"}});
        if (console) send_command_result(0, words[0], 1 /* GM_COMMAND_UNKNOWN */, output);
        return true;
    }

    context.args.assign(words.begin() + static_cast<std::ptrdiff_t>(used), words.end());
    context.failed = false;
    if (!console) context.player = world_.player_of(*context.session);
    current_command_ = command->name;
    current_session_ = session_id;
    set_audit_target(0, 0);

    output = command->handler(context);

    const char* result = context.failed ? "error" : "ok";
    std::string args;
    for (const auto& arg : context.args) args += (args.empty() ? "" : " ") + arg;
    audit(actor, command->permission, audit_target_account_, audit_target_guid_, true,
          {{"command", command->name}, {"args", args}, {"result", result}});
    metrics().increment("gm_commands_total." + command->name + "." + result);
    log::info("gm.command", {{"command", command->name},
                             {"actor_level", static_cast<int>(context.access_level)},
                             {"result", result}});
    // In game the caller (14) shows the output; only the console prints it here.
    // Answers that arrive later (reply_later) go as SMSG_GM_COMMAND_RESULT.
    if (console && !output.empty()) send_command_result(0, command->name, context.failed ? 2 : 0, output);
    current_command_.clear();
    current_session_ = 0;
    return true;
}

void Moderation::send_command_result(std::uint64_t session_id, std::string_view command, std::uint8_t result,
                                     std::string_view message) {
    if (session_id == 0) {
        const std::string line = "[" + std::string(command) + "] " + std::string(message);
        if (console_output_) {
            console_output_(line);
        } else {
            std::cout << line << std::endl;  // the server console
        }
        return;
    }
    Session* session = world_.find_session(session_id);
    if (!session) return;
    ByteBuffer payload;
    payload.write_string(command);
    payload.write_u8(result);
    payload.write_string(message);
    session->send({Opcode::SMSG_GM_COMMAND_RESULT, std::move(payload)});
}

void Moderation::Reply::operator()(std::string_view message, bool ok) const {
    self->send_command_result(session_id, command, ok ? 0 : 2, message);
}

Moderation::Reply Moderation::reply_later() const { return Reply{const_cast<Moderation*>(this), current_session_, current_command_}; }

// ----------------------------------------------------------------- audit ---

void Moderation::audit(std::uint32_t actor, std::string_view permission, std::uint32_t target_account,
                       std::uint64_t target_guid, bool is_allowed, const nlohmann::json& detail) {
    const std::string text_detail = detail.dump();
    target_guid = ObjectGuid{target_guid}.counter();  // characters.guid, as in every table
    if (auto* accounts = world_.services().get<IAccounts>()) {
        accounts->log_gm_action(actor, permission, target_account, target_guid, is_allowed, text_detail);
        return;
    }
    const auto realm = static_cast<std::int64_t>(world_.settings().realm_id);
    world_.auth_db().post([actor, permission = std::string(permission), target_account, target_guid, is_allowed, realm,
                           text_detail](db::Database& db) {
        db.prepare("INSERT INTO gm_action_log (actor_account_id, realm_id, permission, target_account_id,"
                   " target_character_guid, allowed, created_at, detail) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8)")
            .bind(1, static_cast<std::int64_t>(actor))
            .bind(2, realm)
            .bind(3, permission)
            .bind(4, static_cast<std::int64_t>(target_account))
            .bind(5, static_cast<std::int64_t>(target_guid))
            .bind(6, is_allowed ? 1 : 0)
            .bind(7, db::unix_now())
            .bind(8, text_detail)
            .run();
    });
}

void Moderation::audit_system(std::string_view permission, std::uint32_t target_account, std::uint64_t target_guid,
                              const nlohmann::json& detail) {
    // Automatic actions: actor -1 (01's convention), written directly because
    // IAccounts takes unsigned account ids.
    const auto realm = static_cast<std::int64_t>(world_.settings().realm_id);
    target_guid = ObjectGuid{target_guid}.counter();
    world_.auth_db().post([permission = std::string(permission), target_account, target_guid, realm,
                           text_detail = detail.dump()](db::Database& db) {
        db.prepare("INSERT INTO gm_action_log (actor_account_id, realm_id, permission, target_account_id,"
                   " target_character_guid, allowed, created_at, detail) VALUES (-1, ?1, ?2, ?3, ?4, 1, ?5, ?6)")
            .bind(1, realm)
            .bind(2, permission)
            .bind(3, static_cast<std::int64_t>(target_account))
            .bind(4, static_cast<std::int64_t>(target_guid))
            .bind(5, db::unix_now())
            .bind(6, text_detail)
            .run();
    });
}

// --------------------------------------------------------------- helpers ---

std::int64_t Moderation::now_unix() const {
    return start_unix_ + static_cast<std::int64_t>(world_.now_ms() / 1000);
}

std::string Moderation::text(std::string_view key, std::initializer_list<std::string> args) const {
    auto it = texts_.find(std::string(key));
    std::string out = (it != texts_.end() && it->is_string()) ? it->get<std::string>() : std::string(key);
    std::size_t index = 0;
    for (const auto& arg : args) {
        const std::string marker = "{" + std::to_string(index++) + "}";
        for (auto pos = out.find(marker); pos != std::string::npos; pos = out.find(marker, pos + arg.size())) {
            out.replace(pos, marker.size(), arg);
        }
    }
    return out;
}

void Moderation::send_gm_message(const Player& player, std::uint8_t kind, std::string_view message) {
    ByteBuffer payload;
    payload.write_u8(kind);
    payload.write_string(message);
    world_.send_to(player, {Opcode::SMSG_GM_MESSAGE, std::move(payload)});
}

void Moderation::alert_staff(std::uint8_t min_level, std::string_view message) {
    world_.for_each_player([&](Player& p) {
        if (level_of(p) >= min_level) send_gm_message(p, 2 /* GM_MESSAGE_STAFF_ALERT */, message);
    });
}

void Moderation::find_character(const std::string& name, std::function<void(std::optional<CharacterRef>)> done) {
    if (Player* p = world_.find_player_by_name(name)) {
        CharacterRef ref{p->guid().raw, p->account_id, p->name, p->level, p->race_id, p->class_id, p->position, true};
        done(ref);
        return;
    }
    auto found = std::make_shared<std::optional<CharacterRef>>();
    world_.characters_db().post(
        [name, found](db::Database& db) {
            auto q = db.prepare(
                "SELECT guid, account_id, name, level, race_id, class_id, map_id, position_x, position_y"
                " FROM characters WHERE name = ?1 COLLATE NOCASE AND deleted_at IS NULL");
            q.bind(1, name);
            if (!q.step()) return;
            CharacterRef ref;
            ref.guid = ObjectGuid::make(GuidType::player, static_cast<std::uint64_t>(q.column_int(0))).raw;
            ref.account_id = static_cast<std::uint32_t>(q.column_int(1));
            ref.name = q.column_text(2);
            ref.level = static_cast<std::uint8_t>(q.column_int(3));
            ref.race_id = static_cast<std::uint8_t>(q.column_int(4));
            ref.class_id = static_cast<std::uint8_t>(q.column_int(5));
            ref.position.map_id = static_cast<std::uint32_t>(q.column_int(6));
            ref.position.x = static_cast<float>(q.column_double(7));
            ref.position.y = static_cast<float>(q.column_double(8));
            *found = ref;
        },
        [found, done = std::move(done)] { done(*found); });
}

std::optional<std::string> Moderation::reason_from(CommandContext& context, std::size_t from,
                                                   std::string& output) const {
    std::string reason;
    for (std::size_t i = from; i < context.args.size(); ++i) reason += (reason.empty() ? "" : " ") + context.args[i];
    if (utf8_length(reason) < rules_.min_reason) {
        context.failed = true;
        output = text("cmd.reason_required", {std::to_string(rules_.min_reason)});
        return std::nullopt;
    }
    return reason;
}

bool Moderation::outranks(const CommandContext& context, const Player& target) const {
    return context.access_level > level_of(target);
}

bool Moderation::map_exists(std::uint32_t map_id) const {
    const auto* terrain = world_.services().get<ITerrain>();
    return !is_instance_map(map_id) || !terrain || terrain->static_map(map_id) != nullptr;
}

void Moderation::teleport(Player& player, const Position& to) {
    if (auto* zones = world_.services().get<IZones>(); zones && zones->teleport(player, to)) return;
    if (auto* visibility = world_.services().get<IVisibility>()) {
        visibility->relocate(player, to);
        return;
    }
    player.position = to;
}

// ------------------------------------------------------------ IModeration ---

bool Moderation::is_gm_mode(const Player& player) const {
    const auto* state = player.get<GmState>();
    return state && state->gm_mode && level_of(player) >= 1;
}

bool Moderation::can_see(const Player& viewer, const Player& target) const {
    const auto* state = target.get<GmState>();
    if (!state || state->visible || level_of(target) == 0) return true;
    return level_of(viewer) >= 1;  // invisible GMs are seen only by staff (R17)
}

bool Moderation::is_frozen(const Player& player) const {
    const auto* state = player.get<GmState>();
    return state && state->frozen;
}

bool Moderation::is_immortal(const Player& player) const {
    const auto* state = player.get<GmState>();
    return state && state->immortal && level_of(player) >= 1;
}

float Moderation::speed_factor(const Player& player) const {
    const auto* state = player.get<GmState>();
    return state && state->speed != 1.0f && level_of(player) >= 1 ? state->speed : 1.0f;
}

}  // namespace tf::moderation
