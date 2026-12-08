// Help tickets (R18-R26), player reports, the child safety protocol (R24),
// .traer confirmations, the GM state CharacterPart and the events 19 listens to.
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/character_store.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s19_moderation/moderation.hpp"
#include "game/systems/s19_moderation/text_utils.hpp"
#include "game/world.hpp"

#include <algorithm>

namespace tf::moderation {

namespace {

// Wire values (shared/protocol/opcodes/19-moderation.json).
enum class TicketReply : std::uint8_t { ok = 0, already_open, daily_limit, invalid_text, invalid_category, not_found };
enum class ReportReply : std::uint8_t { received = 0, invalid_target, already_reported, throttled, invalid_category };
constexpr std::uint8_t kClientTicketCategories = 7;  // TICKET_CAT_AUTO_REPORT is server-only
constexpr std::uint8_t kMsgInfo = 3;

void send_ticket_result(Session& session, TicketReply result, std::uint32_t ticket_id) {
    ByteBuffer payload;
    payload.write_u8(static_cast<std::uint8_t>(result));
    payload.write_u32(ticket_id);
    session.send({Opcode::SMSG_GMTICKET_RESULT, std::move(payload)});
}

void send_report_result(Session& session, ReportReply result) {
    ByteBuffer payload;
    payload.write_u8(static_cast<std::uint8_t>(result));
    session.send({Opcode::SMSG_REPORT_RESULT, std::move(payload)});
}

std::uint64_t counter_of(std::uint64_t raw_guid) { return ObjectGuid{raw_guid}.counter(); }

}  // namespace

// ------------------------------------------------------------- tickets ---

const Ticket* Moderation::find_ticket(std::uint32_t id) const {
    auto it = tickets_.find(id);
    return it == tickets_.end() ? nullptr : &it->second;
}

Ticket* Moderation::open_ticket_of(std::uint64_t character_guid) {
    for (auto& [id, t] : tickets_) {
        if (t.character_guid == character_guid && !t.opened_by_system && t.status != TicketStatus::closed) return &t;
    }
    return nullptr;
}

std::vector<const Ticket*> Moderation::queue() const {
    std::vector<const Ticket*> out;
    for (const auto& [id, t] : tickets_) {
        if (t.status != TicketStatus::closed && t.status != TicketStatus::answered) out.push_back(&t);
    }
    // R26: by priority, then by age.
    std::sort(out.begin(), out.end(), [](const Ticket* a, const Ticket* b) {
        if (a->priority != b->priority) return a->priority > b->priority;
        return a->created_at != b->created_at ? a->created_at < b->created_at : a->id < b->id;
    });
    return out;
}

std::uint16_t Moderation::queue_position(const Ticket& ticket) const {
    const auto list = queue();
    for (std::size_t i = 0; i < list.size(); ++i) {
        if (list[i]->id == ticket.id) return static_cast<std::uint16_t>(std::min<std::size_t>(i + 1, 0xFFFF));
    }
    return 0;
}

std::uint32_t Moderation::create_ticket(Ticket ticket) {
    ticket.id = next_ticket_id_++;
    const auto& category = rules_.ticket_categories[ticket.category];
    ticket.priority = category.priority;
    ticket.created_at = ticket.updated_at = now_unix();
    ticket.status = TicketStatus::open;
    const auto id = ticket.id;
    tickets_[id] = std::move(ticket);
    Ticket& stored = tickets_[id];
    persist(stored);
    metrics().increment("tickets_created." + category.code);
    log::info("ticket.created", {{"category", category.code}, {"priority", static_cast<int>(stored.priority)}});
    if (category.child_safety) child_safety_alert(stored, stored.opened_by_system ? "report" : "ticket");
    return id;
}

void Moderation::persist(const Ticket& t) {
    const std::string code = rules_.ticket_categories[t.category].code;
    world_.characters_db().post([t, code](db::Database& db) {
        auto nullable_int = [](db::Statement& s, int index, std::int64_t value) {
            if (value == 0) s.bind_null(index); else s.bind(index, value);
        };
        auto stmt = db.prepare(
            "INSERT OR REPLACE INTO gm_ticket (id, character_guid, opened_by_system, account_id, category, priority, text,"
            " map_id, pos_x, pos_y, status, assigned_to_account_id, gm_response, response_delivered, internal_comment,"
            " need_more_help, view_count, created_at, updated_at, closed_at, first_response_at, hold_evidence_until)"
            " VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15, ?16, ?17, ?18, ?19, ?20, ?21, ?22)");
        stmt.bind(1, static_cast<std::int64_t>(t.id))
            .bind(2, static_cast<std::int64_t>(counter_of(t.character_guid)))
            .bind(3, t.opened_by_system ? 1 : 0)
            .bind(4, static_cast<std::int64_t>(t.account_id))
            .bind(5, code)
            .bind(6, static_cast<int>(t.priority))
            .bind(7, t.text)
            .bind(8, static_cast<std::int64_t>(t.position.map_id))
            .bind(9, static_cast<double>(t.position.x))
            .bind(10, static_cast<double>(t.position.y))
            .bind(11, static_cast<int>(t.status));
        nullable_int(stmt, 12, t.assigned_to);
        if (t.response.empty()) stmt.bind_null(13); else stmt.bind(13, t.response);
        stmt.bind(14, t.response_delivered ? 1 : 0);
        if (t.internal_comment.empty()) stmt.bind_null(15); else stmt.bind(15, t.internal_comment);
        stmt.bind(16, t.need_more_help ? 1 : 0)
            .bind(17, static_cast<std::int64_t>(t.view_count))
            .bind(18, t.created_at)
            .bind(19, t.updated_at);
        nullable_int(stmt, 20, t.closed_at);
        nullable_int(stmt, 21, t.first_response_at);
        nullable_int(stmt, 22, t.hold_evidence_until);
        stmt.run();
    });
}

void Moderation::change_status(Ticket& t, TicketStatus to, std::uint32_t actor) {
    const auto from = t.status;
    t.status = to;
    t.updated_at = now_unix();
    if (to == TicketStatus::closed) {
        t.closed_at = t.updated_at;
        // R24: the chat evidence of grave tickets stays 90 days after closing.
        if (rules_.ticket_categories[t.category].child_safety) {
            t.hold_evidence_until = t.closed_at + static_cast<std::int64_t>(rules_.evidence_days) * 86400;
        }
    }
    log::info("ticket.status_changed", {{"from", static_cast<int>(from)},
                                        {"to", static_cast<int>(to)},
                                        {"age_minutes", (t.updated_at - t.created_at) / 60}});
    audit(actor, "ticket.manage", t.account_id, t.character_guid, true,
          {{"ticket_id", t.id}, {"from", static_cast<int>(from)}, {"to", static_cast<int>(to)}});
    persist(t);
    forget_if_done(t.id);
}

void Moderation::forget_if_done(std::uint32_t id) {
    auto it = tickets_.find(id);
    if (it == tickets_.end()) return;
    const Ticket& t = it->second;
    if (t.status == TicketStatus::closed && (t.response.empty() || t.response_delivered)) tickets_.erase(it);
}

void Moderation::deliver_response(Ticket& t) {
    if (t.response.empty() || t.response_delivered) return;
    Player* player = world_.find_player(ObjectGuid{t.character_guid});
    if (!player || t.opened_by_system) return;
    ByteBuffer payload;
    payload.write_u32(t.id);
    payload.write_string(t.response);
    world_.send_to(*player, {Opcode::SMSG_GMTICKET_RESPONSE, std::move(payload)});
    t.response_delivered = true;
    persist(t);
    forget_if_done(t.id);
}

void Moderation::child_safety_alert(const Ticket& t, std::string_view source) {
    // R24 and decision 10: top priority, the administrators online are told,
    // and the log carries the alert (never the text).
    log::warn("moderation.child_safety_alert", {{"ticket_id", t.id}, {"source", source}});
    metrics().increment("moderation.child_safety_alerts");
    alert_staff(3, text("alert.child_safety", {std::to_string(t.id)}));
}

std::uint32_t Moderation::open_system_ticket(std::string_view category, std::uint32_t account_id,
                                             std::uint64_t character_guid, std::string_view message) {
    std::uint8_t index = kClientTicketCategories;  // auto_report
    for (std::size_t i = 0; i < rules_.ticket_categories.size(); ++i) {
        if (rules_.ticket_categories[i].code == category) index = static_cast<std::uint8_t>(i);
    }
    if (index >= rules_.ticket_categories.size()) index = static_cast<std::uint8_t>(rules_.ticket_categories.size() - 1);
    const std::string clean = clean_text(message).substr(0, rules_.ticket_max_text);
    // R25: an open system ticket about the same character is updated, not duplicated.
    for (auto& [id, t] : tickets_) {
        if (t.opened_by_system && t.character_guid == character_guid && t.category == index &&
            t.status != TicketStatus::closed) {
            if (t.text.size() + clean.size() + 3 <= rules_.ticket_max_text * 4) t.text += " | " + clean;
            t.updated_at = now_unix();
            persist(t);
            return id;
        }
    }
    Ticket t;
    t.character_guid = character_guid;
    t.account_id = account_id;
    t.category = index;
    t.text = clean;
    t.opened_by_system = true;
    if (Player* p = world_.find_player(ObjectGuid{character_guid})) t.position = p->position;
    const auto id = create_ticket(std::move(t));
    audit_system("ticket.system", account_id, character_guid,
                 {{"ticket_id", id}, {"category", rules_.ticket_categories[index].code}});
    return id;
}

// ---------------------------------------------------- player's opcodes ---

void Moderation::register_opcodes() {
    auto& table = world_.opcodes();

    table.add(Opcode::CMSG_GMTICKET_CREATE, SessionState::in_world, [this](Session& session, Packet& packet) {
        Player* player = world_.player_of(session);
        auto category = packet.payload.read_u8();
        auto raw_text = packet.payload.read_string(4 * rules_.ticket_max_text);
        if (!player || !category || !raw_text) return;
        if (*category >= kClientTicketCategories || *category >= rules_.ticket_categories.size()) {
            return send_ticket_result(session, TicketReply::invalid_category, 0);
        }
        if (Ticket* open = open_ticket_of(player->guid().raw)) {
            return send_ticket_result(session, TicketReply::already_open, open->id);  // R19
        }
        auto& today = tickets_by_account_today_[player->account_id];
        while (!today.empty() && today.front() <= now_unix() - 86400) today.pop_front();
        if (today.size() >= rules_.tickets_per_account_per_day) {
            return send_ticket_result(session, TicketReply::daily_limit, 0);
        }
        // R20: no word filter (the GM must read the offending word), only control characters out.
        std::string message = clean_text(*raw_text);
        const auto length = utf8_length(message);
        if (length < rules_.ticket_min_text || length > rules_.ticket_max_text) {
            return send_ticket_result(session, TicketReply::invalid_text, 0);
        }
        Ticket t;
        t.character_guid = player->guid().raw;
        t.account_id = player->account_id;
        t.category = *category;
        t.text = std::move(message);
        t.position = player->position;  // R18
        today.push_back(now_unix());
        send_ticket_result(session, TicketReply::ok, create_ticket(std::move(t)));
    });

    table.add(Opcode::CMSG_GMTICKET_UPDATE_TEXT, SessionState::in_world, [this](Session& session, Packet& packet) {
        Player* player = world_.player_of(session);
        auto raw_text = packet.payload.read_string(4 * rules_.ticket_max_text);
        if (!player || !raw_text) return;
        Ticket* t = open_ticket_of(player->guid().raw);
        if (!t) return send_ticket_result(session, TicketReply::not_found, 0);
        std::string message = clean_text(*raw_text);
        const auto length = utf8_length(message);
        if (length < rules_.ticket_min_text || length > rules_.ticket_max_text) {
            return send_ticket_result(session, TicketReply::invalid_text, t->id);
        }
        t->text = std::move(message);
        t->updated_at = now_unix();
        persist(*t);
        send_ticket_result(session, TicketReply::ok, t->id);
    });

    table.add(Opcode::CMSG_GMTICKET_DELETE, SessionState::in_world, [this](Session& session, Packet&) {
        Player* player = world_.player_of(session);
        if (!player) return;
        Ticket* t = open_ticket_of(player->guid().raw);
        if (!t) return send_ticket_result(session, TicketReply::not_found, 0);
        const auto id = t->id;
        change_status(*t, TicketStatus::closed, player->account_id);
        send_ticket_result(session, TicketReply::ok, id);
    });

    table.add(Opcode::CMSG_GMTICKET_GET, SessionState::in_world, [this](Session& session, Packet&) {
        Player* player = world_.player_of(session);
        if (!player) return;
        auto& last = last_status_request_ms_[player->guid().raw];
        if (last != 0 && world_.now_ms() < last + rules_.status_request_seconds * 1000ull) return;  // pace
        last = world_.now_ms() == 0 ? 1 : world_.now_ms();
        const Ticket* t = open_ticket_of(player->guid().raw);
        ByteBuffer payload;
        payload.write_u8(t ? 1 : 0);
        payload.write_u32(t ? t->id : 0);
        payload.write_u8(t ? static_cast<std::uint8_t>(t->status) : 0);
        payload.write_u8(t ? t->category : 0);
        payload.write_u16(t ? queue_position(*t) : 0);
        payload.write_u64(t ? static_cast<std::uint64_t>(t->created_at) : 0);
        session.send({Opcode::SMSG_GMTICKET_STATUS, std::move(payload)});
    });

    table.add(Opcode::CMSG_GMTICKET_NEED_MORE_HELP, SessionState::in_world, [this](Session& session, Packet& packet) {
        Player* player = world_.player_of(session);
        auto id = packet.payload.read_u32();
        if (!player || !id) return;
        auto it = tickets_.find(*id);
        if (it == tickets_.end() || it->second.character_guid != player->guid().raw ||
            it->second.status != TicketStatus::answered) {
            return send_ticket_result(session, TicketReply::not_found, *id);
        }
        it->second.need_more_help = true;
        change_status(it->second, TicketStatus::open, player->account_id);  // R22
        send_ticket_result(session, TicketReply::ok, *id);
    });

    table.add(Opcode::CMSG_REPORT_PLAYER, SessionState::in_world, [this](Session& session, Packet& packet) {
        Player* reporter = world_.player_of(session);
        auto target_guid = packet.payload.read_u64();
        auto category = packet.payload.read_u8();
        auto comment = packet.payload.read_string(4 * rules_.report_max_comment);
        if (!reporter || !target_guid || !category || !comment) return;
        if (*category >= rules_.report_categories.size()) return send_report_result(session, ReportReply::invalid_category);
        Player* target = world_.find_player(ObjectGuid{*target_guid});
        if (!target || target == reporter) return send_report_result(session, ReportReply::invalid_target);

        const auto now_ms = world_.now_ms();
        auto& sent = reports_sent_ms_[reporter->guid().raw];
        while (!sent.empty() && sent.front() + 3'600'000 <= now_ms) sent.pop_front();
        if (sent.size() >= rules_.reports_per_hour) return send_report_result(session, ReportReply::throttled);
        const auto key = std::make_pair(reporter->guid().raw, target->guid().raw);
        if (auto it = last_report_ms_.find(key);
            it != last_report_ms_.end() && now_ms < it->second + rules_.report_duplicate_minutes * 60'000ull) {
            return send_report_result(session, ReportReply::already_reported);
        }
        sent.push_back(now_ms);
        last_report_ms_[key] = now_ms;

        std::string clean = clean_text(*comment);
        if (utf8_length(clean) > rules_.report_max_comment) clean.resize(rules_.report_max_comment);
        const auto& kind = rules_.report_categories[*category];
        // Child safety reports always open a top-priority ticket (R24); offensive
        // names enter as a ticket too (R32). The rest wait in .reportes.
        std::uint32_t ticket_id = 0;
        if (kind.child_safety) {
            ticket_id = open_system_ticket("peligro_para_menor", target->account_id, target->guid().raw, clean);
        } else if (kind.code == "nombre_ofensivo") {
            ticket_id = open_system_ticket("auto_report", target->account_id, target->guid().raw,
                                           text("report.name_ticket", {target->name}));
        }
        world_.characters_db().post([reporter_guid = counter_of(reporter->guid().raw), reporter_account = reporter->account_id,
                                     target_guid = counter_of(target->guid().raw), target_account = target->account_id,
                                     category = *category, clean, ticket_id, now = now_unix()](db::Database& db) {
            auto stmt = db.prepare(
                "INSERT INTO player_report (reporter_character_guid, reporter_account_id, reported_character_guid,"
                " reported_account_id, category, comment, ticket_id, created_at) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8)");
            stmt.bind(1, static_cast<std::int64_t>(reporter_guid))
                .bind(2, static_cast<std::int64_t>(reporter_account))
                .bind(3, static_cast<std::int64_t>(target_guid))
                .bind(4, static_cast<std::int64_t>(target_account))
                .bind(5, static_cast<int>(category))
                .bind(6, clean);
            if (ticket_id) stmt.bind(7, static_cast<std::int64_t>(ticket_id)); else stmt.bind_null(7);
            stmt.bind(8, now).run();
        });
        metrics().increment("player_reports_total." + kind.code);
        log::info("moderation.report_created", {{"category", kind.code}, {"ticket", ticket_id != 0}});
        send_report_result(session, ReportReply::received);
    });

    table.add(Opcode::CMSG_GM_SUMMON_RESPONSE, SessionState::in_world, [this](Session& session, Packet& packet) {
        Player* player = world_.player_of(session);
        auto accept = packet.payload.read_u8();
        if (!player || !accept) return;
        auto it = pending_summons_.find(player->guid().raw);
        if (it == pending_summons_.end()) return;
        const auto summon = it->second;
        pending_summons_.erase(it);
        if (world_.now_ms() > summon.expires_ms) return;
        Player* gm = world_.find_player(ObjectGuid{summon.gm_guid});
        if (!gm) return;
        if (*accept == 0) {
            send_gm_message(*gm, kMsgInfo, text("traer.refused", {player->name}));
            return;
        }
        teleport(*player, gm->position);
        send_gm_message(*gm, kMsgInfo, text("traer.ok", {player->name}));
    });
}

// ------------------------------------------------------- GM commands ---

void Moderation::register_ticket_commands() {
    auto usage = [this](CommandContext& c) {
        c.failed = true;
        auto it = commands_.find(current_command_);
        return text("cmd.usage", {it != commands_.end() ? it->second.help : current_command_});
    };
    // Resolves "<id>" in args[0] to a live ticket, or fails the command.
    auto ticket_arg = [this](CommandContext& c, std::string& output) -> Ticket* {
        auto id = c.args.empty() ? std::nullopt : parse_number(c.args[0], 1, 0xFFFFFFFF);
        auto it = id ? tickets_.find(static_cast<std::uint32_t>(*id)) : tickets_.end();
        if (it == tickets_.end()) {
            c.failed = true;
            output = text("ticket.not_found", {c.args.empty() ? std::string() : c.args[0]});
            return nullptr;
        }
        set_audit_target(it->second.account_id, it->second.character_guid);
        return &it->second;
    };
    auto actor_of = [](const CommandContext& c) -> std::uint32_t { return c.session ? c.session->account_id() : 0; };
    // R21: the assigned GM, or an administrator (or the console), may answer and close.
    auto may_manage = [actor_of](const CommandContext& c, const Ticket& t) {
        return t.assigned_to == 0 || t.assigned_to == actor_of(c) || c.access_level >= 3;
    };
    auto status_name = [this](TicketStatus s) { return text("ticket.status." + std::to_string(static_cast<int>(s))); };

    register_command("ticket lista", "ticket.manage", 1, "", [this, status_name](CommandContext&) -> std::string {
        const auto list = queue();
        if (list.empty()) return text("ticket.list_empty");
        std::string out = text("ticket.list_header", {std::to_string(list.size())});
        const auto now = now_unix();
        for (std::size_t i = 0; i < list.size() && i < 15; ++i) {
            const Ticket& t = *list[i];
            out += "\n" + text("ticket.list_line", {std::to_string(t.id), rules_.ticket_categories[t.category].code,
                                                    std::to_string(t.priority), status_name(t.status),
                                                    std::to_string((now - t.created_at) / 60)});
        }
        return out;
    });

    register_command("ticket ver", "ticket.manage", 1, "",
                     [this, usage, ticket_arg, status_name](CommandContext& c) -> std::string {
                         if (c.args.size() != 1) return usage(c);
                         std::string output;
                         Ticket* t = ticket_arg(c, output);
                         if (!t) return output;
                         ++t->view_count;
                         persist(*t);
                         return text("ticket.view", {std::to_string(t->id), rules_.ticket_categories[t->category].code,
                                                     status_name(t->status), std::to_string(counter_of(t->character_guid)),
                                                     t->text, t->response, t->internal_comment});
                     });

    register_command("ticket asignar", "ticket.manage", 1, "",
                     [this, usage, ticket_arg, actor_of](CommandContext& c) -> std::string {
                         if (c.args.size() != 1) return usage(c);
                         std::string output;
                         Ticket* t = ticket_arg(c, output);
                         if (!t) return output;
                         t->assigned_to = actor_of(c);
                         change_status(*t, TicketStatus::assigned, actor_of(c));
                         return text("ticket.assigned", {c.args[0]});
                     });

    register_command("ticket responder", "ticket.manage", 1, "",
                     [this, usage, ticket_arg, actor_of, may_manage](CommandContext& c) -> std::string {
                         if (c.args.size() < 2) return usage(c);
                         std::string output;
                         Ticket* t = ticket_arg(c, output);
                         if (!t) return output;
                         if (!may_manage(c, *t)) {
                             c.failed = true;
                             return text("ticket.not_yours");
                         }
                         std::string answer;
                         for (std::size_t i = 1; i < c.args.size(); ++i) answer += (answer.empty() ? "" : " ") + c.args[i];
                         t->response = clean_text(answer).substr(0, rules_.ticket_max_text * 4);
                         t->response_delivered = false;
                         if (t->first_response_at == 0) {
                             t->first_response_at = now_unix();
                             log::info("ticket.first_response",
                                       {{"category", rules_.ticket_categories[t->category].code},
                                        {"minutes", (t->first_response_at - t->created_at) / 60}});
                         }
                         const auto id = t->id;
                         change_status(*t, TicketStatus::answered, actor_of(c));
                         if (auto it = tickets_.find(id); it != tickets_.end()) deliver_response(it->second);
                         return text("ticket.answered", {std::to_string(id)});
                     });

    register_command("ticket cerrar", "ticket.manage", 1, "",
                     [this, usage, ticket_arg, actor_of, may_manage](CommandContext& c) -> std::string {
                         if (c.args.size() != 1) return usage(c);
                         std::string output;
                         Ticket* t = ticket_arg(c, output);
                         if (!t) return output;
                         if (!may_manage(c, *t)) {
                             c.failed = true;
                             return text("ticket.not_yours");
                         }
                         change_status(*t, TicketStatus::closed, actor_of(c));
                         return text("ticket.closed", {c.args[0]});
                     });

    register_command("ticket escalar", "ticket.manage", 1, "",
                     [this, usage, ticket_arg, actor_of](CommandContext& c) -> std::string {
                         if (c.args.size() != 1) return usage(c);
                         std::string output;
                         Ticket* t = ticket_arg(c, output);
                         if (!t) return output;
                         t->assigned_to = 0;
                         change_status(*t, TicketStatus::escalated, actor_of(c));
                         return text("ticket.escalated", {c.args[0]});
                     });

    register_command("ticket comentar", "ticket.manage", 1, "",
                     [this, usage, ticket_arg](CommandContext& c) -> std::string {
                         if (c.args.size() < 2) return usage(c);
                         std::string output;
                         Ticket* t = ticket_arg(c, output);
                         if (!t) return output;
                         std::string note;
                         for (std::size_t i = 1; i < c.args.size(); ++i) note += (note.empty() ? "" : " ") + c.args[i];
                         t->internal_comment += (t->internal_comment.empty() ? "" : " | ") + clean_text(note);
                         t->updated_at = now_unix();
                         persist(*t);
                         return text("ticket.commented", {c.args[0]});
                     });

    register_command("reportes", "moderation.reports_view", 1, "", [this, usage](CommandContext& c) -> std::string {
        if (c.args.size() > 1) return usage(c);
        const std::string name = c.args.empty() ? std::string() : c.args[0];
        struct Row {
            std::int64_t id, category, ticket;
            std::string reporter, reported;
        };
        auto rows = std::make_shared<std::vector<Row>>();
        world_.characters_db().post(
            [rows, name](db::Database& db) {
                auto q = db.prepare(
                    "SELECT r.id, r.category, COALESCE(r.ticket_id, 0), COALESCE(a.name, '?'), COALESCE(b.name, '?')"
                    " FROM player_report r LEFT JOIN characters a ON a.guid = r.reporter_character_guid"
                    " LEFT JOIN characters b ON b.guid = r.reported_character_guid"
                    " WHERE ?1 = '' OR b.name = ?1 COLLATE NOCASE ORDER BY r.id DESC LIMIT 10");
                q.bind(1, name);
                while (q.step()) {
                    rows->push_back({q.column_int(0), q.column_int(1), q.column_int(2), q.column_text(3), q.column_text(4)});
                }
            },
            [this, rows, reply = reply_later()] {
                if (rows->empty()) return reply(text("reportes.empty"));
                std::string out = text("reportes.header");
                for (const auto& r : *rows) {
                    const auto category = static_cast<std::size_t>(r.category);
                    out += "\n" + text("reportes.line",
                                       {std::to_string(r.id), r.reported, r.reporter,
                                        category < rules_.report_categories.size() ? rules_.report_categories[category].code : "?",
                                        r.ticket ? std::to_string(r.ticket) : "-"});
                }
                reply(out);
            });
        return "";
    });
}

// --------------------------------------------------- events, persistence ---

void Moderation::subscribe_events() {
    world_.events().subscribe<PlayerEnteredWorld>([this](const PlayerEnteredWorld& e) {
        // R22: the answer arrives when the player connects; frozen players stay frozen.
        for (auto& [id, t] : tickets_) {
            if (t.character_guid == e.player.raw && !t.response.empty() && !t.response_delivered) {
                deliver_response(t);
                break;  // deliver_response may erase the ticket
            }
        }
        if (Player* player = world_.find_player(e.player); player && is_frozen(*player)) {
            ByteBuffer payload;
            payload.write_u8(1);
            world_.send_to(*player, {Opcode::SMSG_FROZEN_STATE, std::move(payload)});
        }
    });

    // 18 R44: two characters killing each other too often (honor farming).
    world_.events().subscribe<PvpKillTradeSuspected>([this](const PvpKillTradeSuspected& e) {
        const auto key = std::minmax(e.a.raw, e.b.raw);
        const auto now = now_unix();
        if (auto it = kill_trade_alerted_.find(key); it != kill_trade_alerted_.end() && now < it->second + 86400) return;
        kill_trade_alerted_[key] = now;
        Player* a = world_.find_player(e.a);
        Player* b = world_.find_player(e.b);
        const auto id = open_system_ticket(
            "trampas", a ? a->account_id : 0, e.a.raw,
            text("alert.kill_trade_ticket", {a ? a->name : std::to_string(e.a.counter()),
                                             b ? b->name : std::to_string(e.b.counter()), std::to_string(e.kills_24h)}));
        log::warn("moderation.pvp_kill_trade_suspected", {{"kills_24h", e.kills_24h}, {"ticket_id", id}});
        metrics().increment("moderation.kill_trade_alerts");
        alert_staff(1, text("alert.kill_trade", {std::to_string(id)}));
    });
}

CharacterPart Moderation::character_part() {
    CharacterPart part;
    part.name = "s19_moderation";
    part.load = [](db::Database& db, ObjectGuid guid) -> CharacterPart::Apply {
        auto q = db.prepare(
            "SELECT gm_mode, gm_visible, frozen, return_map, return_x, return_y FROM character_gm_state"
            " WHERE character_guid = ?1");
        q.bind(1, static_cast<std::int64_t>(guid.counter()));
        if (!q.step()) return [](Player&) {};
        GmState state;
        state.gm_mode = q.column_int(0) != 0;
        state.visible = q.column_int(1) != 0;
        state.frozen = q.column_int(2) != 0;
        if (!q.column_is_null(3)) {
            Position p;
            p.map_id = static_cast<std::uint32_t>(q.column_int(3));
            p.x = static_cast<float>(q.column_double(4));
            p.y = static_cast<float>(q.column_double(5));
            state.return_to = p;
        }
        return [state](Player& player) {
            auto& s = player.get_or_add<GmState>();
            s.gm_mode = state.gm_mode;
            s.visible = state.visible;
            s.frozen = state.frozen;
            s.return_to = state.return_to;
        };
    };
    part.snapshot = [](const Player& player) -> CharacterPart::Write {
        const auto* found = player.get<GmState>();
        if (!found) return [](db::Database&) {};
        const GmState state = *found;
        const auto guid = static_cast<std::int64_t>(player.guid().counter());
        return [state, guid](db::Database& db) {
            auto stmt = db.prepare(
                "INSERT OR REPLACE INTO character_gm_state (character_guid, gm_mode, gm_visible, frozen, return_map,"
                " return_x, return_y) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7)");
            stmt.bind(1, guid).bind(2, state.gm_mode ? 1 : 0).bind(3, state.visible ? 1 : 0).bind(4, state.frozen ? 1 : 0);
            if (state.return_to) {
                stmt.bind(5, static_cast<std::int64_t>(state.return_to->map_id))
                    .bind(6, static_cast<double>(state.return_to->x))
                    .bind(7, static_cast<double>(state.return_to->y));
            } else {
                stmt.bind_null(5).bind_null(6).bind_null(7);
            }
            stmt.run();
        };
    };
    part.erase = [](db::Database& db, ObjectGuid guid) {
        db.prepare("DELETE FROM character_gm_state WHERE character_guid = ?1")
            .bind(1, static_cast<std::int64_t>(guid.counter()))
            .run();
    };
    return part;
}

// ----------------------------------------------------------------- tick ---

void Moderation::update(std::chrono::milliseconds) {
    const auto now_ms = world_.now_ms();
    for (auto it = pending_summons_.begin(); it != pending_summons_.end();) {
        it = now_ms > it->second.expires_ms ? pending_summons_.erase(it) : std::next(it);
    }
    // Alert: a child safety ticket still unassigned after 15 minutes.
    const auto now = now_unix();
    for (auto& [id, t] : tickets_) {
        if (t.unassigned_alert_sent || t.status != TicketStatus::open) continue;
        if (!rules_.ticket_categories[t.category].child_safety) continue;
        if (now - t.created_at < static_cast<std::int64_t>(rules_.unassigned_alert_minutes) * 60) continue;
        t.unassigned_alert_sent = true;
        log::error("moderation.child_safety_unassigned", {{"ticket_id", t.id}});
        alert_staff(3, text("alert.child_safety_unassigned", {std::to_string(t.id)}));
    }
}

}  // namespace tf::moderation
