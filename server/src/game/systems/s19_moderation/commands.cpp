// The built-in GM commands of 19 (table "Comandos (v0.1)" of the spec).
// Permissions, levels, aliases and help live in data/s19_moderation/commands.json;
// texts in texts.json. Commands of other systems' data (.dar objeto...) call
// their contracts and answer "no disponible" while the system is not installed.
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s01_accounts.hpp"
#include "game/core/contracts/s04_experience.hpp"
#include "game/core/contracts/s07_death.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/core/contracts/s11_mail.hpp"
#include "game/core/contracts/s11_money.hpp"
#include "game/core/contracts/s18_breaches.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s19_moderation/moderation.hpp"
#include "game/systems/s19_moderation/text_utils.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <cstdio>

namespace tf::moderation {

namespace {

// SanctionKindWire / GmMessageKind values of the protocol.
constexpr std::uint8_t kWireWarning = 0, kWireMute = 1, kWireSuspension = 2, kWireBan = 3, kWireKick = 4;
constexpr std::uint8_t kMsgAnnouncement = 0, kMsgWarning = 1, kMsgInfo = 3;

const char* sanction_name(SanctionKind kind) {
    switch (kind) {
        case SanctionKind::mute: return "mute";
        case SanctionKind::suspension: return "suspension";
        case SanctionKind::ban: return "ban";
        case SanctionKind::ip_ban: return "ip_ban";
    }
    return "unknown";
}

const char* result_name(SanctionResult result) {
    switch (result) {
        case SanctionResult::ok: return "ok";
        case SanctionResult::denied: return "denied";
        case SanctionResult::invalid_duration: return "invalid_duration";
        case SanctionResult::unknown_account: return "unknown_account";
        case SanctionResult::error: return "error";
    }
    return "error";
}

std::string format_position(const Position& p) {
    char buffer[64];
    std::snprintf(buffer, sizeof buffer, "%u %.1f %.1f", p.map_id, static_cast<double>(p.x), static_cast<double>(p.y));
    return buffer;
}

void send_sanction_notice(World& world, const Player& player, std::uint8_t kind, std::string_view reason,
                          std::int64_t ends_at) {
    ByteBuffer payload;
    payload.write_u8(kind);
    payload.write_string(reason);
    payload.write_u64(static_cast<std::uint64_t>(ends_at < 0 ? 0 : ends_at));
    world.send_to(player, {Opcode::SMSG_SANCTION_NOTICE, std::move(payload)});
}

void send_frozen(World& world, const Player& player, bool frozen) {
    ByteBuffer payload;
    payload.write_u8(frozen ? 1 : 0);
    world.send_to(player, {Opcode::SMSG_FROZEN_STATE, std::move(payload)});
}

std::string join(const std::vector<std::string>& args, std::size_t from) {
    std::string out;
    for (std::size_t i = from; i < args.size(); ++i) out += (out.empty() ? "" : " ") + args[i];
    return out;
}

}  // namespace

void Moderation::register_builtin_commands() {
    // Usage line of the command being run (its help text from the data).
    auto usage = [this](CommandContext& c) {
        c.failed = true;
        auto it = commands_.find(current_command_);
        return text("cmd.usage", {it != commands_.end() ? it->second.help : current_command_});
    };
    auto fail = [](CommandContext& c, std::string message) {
        c.failed = true;
        return message;
    };

    // ---------------------------------------------------------- help, GM mode
    register_command("ayuda", "gm.help", 1, "", [this, fail](CommandContext& c) -> std::string {
        if (!c.args.empty()) {
            std::size_t used = 0;
            const CommandInfo* command = find_command(c.args, used);
            if (!command || !allowed(c, *command)) return fail(c, text("cmd.unknown"));
            return "." + command->help;
        }
        std::string names;
        for (const auto& [key, command] : commands_) {
            if (allowed(c, command)) names += (names.empty() ? "." : ", .") + command.name;
        }
        return text("help.list", {names});
    });

    register_command("gm", "gm.mode", 1, "", [this, usage, fail](CommandContext& c) -> std::string {
        if (!c.player) return fail(c, text("cmd.needs_character"));
        if (c.args.size() != 1 || (c.args[0] != "on" && c.args[0] != "off")) return usage(c);
        const bool on = c.args[0] == "on";
        c.player->get_or_add<GmState>().gm_mode = on;
        return text(on ? "gm.on" : "gm.off");
    });

    register_command("gm visible", "gm.visibility", 2, "", [this, usage, fail](CommandContext& c) -> std::string {
        if (!c.player) return fail(c, text("cmd.needs_character"));
        if (c.args.size() != 1 || (c.args[0] != "si" && c.args[0] != "no")) return usage(c);
        const bool visible = c.args[0] == "si";
        c.player->get_or_add<GmState>().visible = visible;
        return text(visible ? "gm.visible" : "gm.invisible");
    });

    // ----------------------------------------------------- to test the game
    register_command("inmortal", "gm.mode", 1, "", [this, usage, fail](CommandContext& c) -> std::string {
        if (!c.player) return fail(c, text("cmd.needs_character"));
        if (c.args.size() != 1 || (c.args[0] != "on" && c.args[0] != "off")) return usage(c);
        const bool on = c.args[0] == "on";
        c.player->get_or_add<GmState>().immortal = on;
        return text(on ? "inmortal.on" : "inmortal.off");
    });

    register_command("velocidad", "gm.mode", 1, "", [this, usage, fail](CommandContext& c) -> std::string {
        if (!c.player) return fail(c, text("cmd.needs_character"));
        const auto times = c.args.size() == 1 ? parse_number(c.args[0], 1, 10) : std::nullopt;
        if (!times) return usage(c);
        c.player->get_or_add<GmState>().speed = static_cast<float>(*times);
        return text("velocidad.ok", {std::to_string(*times)});
    });

    // ------------------------------------------------------------- teleports
    register_command("ir", "character.teleport", 1, "", [this, usage, fail](CommandContext& c) -> std::string {
        if (!c.player) return fail(c, text("cmd.needs_character"));
        if (c.args.size() != 1) return usage(c);
        Player* target = world_.find_player_by_name(c.args[0]);
        if (!target) return fail(c, text("cmd.not_online", {c.args[0]}));
        set_audit_target(target->account_id, target->guid().raw);
        c.player->get_or_add<GmState>().return_to = c.player->position;
        teleport(*c.player, target->position);  // R5: .ir works on anyone
        return text("ir.ok", {target->name});
    });

    register_command("traer", "character.summon", 2, "", [this, usage, fail](CommandContext& c) -> std::string {
        if (!c.player) return fail(c, text("cmd.needs_character"));
        if (c.args.size() != 1) return usage(c);
        Player* target = world_.find_player_by_name(c.args[0]);
        if (!target) return fail(c, text("cmd.not_online", {c.args[0]}));
        if (target == c.player) return fail(c, text("cmd.not_yourself"));
        set_audit_target(target->account_id, target->guid().raw);
        if (!outranks(c, *target)) return fail(c, text("cmd.target_rank"));
        // R9: without confirmation only if frozen or in a ticket with this GM.
        const Ticket* ticket = open_ticket_of(target->guid().raw);
        const bool in_ticket = ticket && ticket->assigned_to == c.player->account_id;
        if (is_frozen(*target) || in_ticket) {
            teleport(*target, c.player->position);
            send_gm_message(*target, kMsgInfo, text("traer.moved", {c.player->name}));
            return text("traer.ok", {target->name});
        }
        pending_summons_[target->guid().raw] = {c.player->guid().raw,
                                               world_.now_ms() + rules_.summon_expires_seconds * 1000ull};
        ByteBuffer payload;
        payload.write_string(c.player->name);
        payload.write_u16(static_cast<std::uint16_t>(rules_.summon_expires_seconds));
        world_.send_to(*target, {Opcode::SMSG_GM_SUMMON_REQUEST, std::move(payload)});
        return text("traer.asked", {target->name});
    });

    register_command("tele", "character.teleport", 1, "", [this, usage, fail](CommandContext& c) -> std::string {
        if (!c.player) return fail(c, text("cmd.needs_character"));
        if (c.args.size() == 1) {  // a place by its key: its square, or the ground next to it
            const auto* terrain = world_.services().get<ITerrain>();
            const auto place = terrain ? terrain->place(c.args[0]) : std::nullopt;
            if (!place) return fail(c, text("tele.no_place", {c.args[0]}));
            Position to = c.player->position;
            to.map_id = place->map_id;
            to.x = place->x;
            to.y = place->y;
            for (const char* name : {"plaza", "inn"}) {
                if (const auto at = terrain->mark(c.args[0], name)) {
                    to.x = at->x;
                    to.y = at->y;
                    break;
                }
            }
            if (!terrain->is_dry_land(to.map_id, to.x, to.y)) {
                if (const auto near = terrain->find_walkable_near(to.map_id, to.x, to.y, 32.0f)) {
                    to.x = near->x;
                    to.y = near->y;
                }
            }
            c.player->get_or_add<GmState>().return_to = c.player->position;
            teleport(*c.player, to);
            return text("tele.ok", {place->name});
        }
        if (c.args.size() != 3) return usage(c);
        auto map = parse_number(c.args[0], 0, 0xFFFF);
        auto x = parse_float(c.args[1]);
        auto y = parse_float(c.args[2]);
        if (!map || !x || !y) return usage(c);
        if (!map_exists(static_cast<std::uint32_t>(*map))) return fail(c, text("tele.no_map"));
        c.player->get_or_add<GmState>().return_to = c.player->position;
        Position to = c.player->position;
        to.map_id = static_cast<std::uint32_t>(*map);
        to.x = *x;
        to.y = *y;
        teleport(*c.player, to);
        return text("tele.ok", {format_position(to)});
    });

    register_command("volver", "character.teleport", 1, "", [this, fail](CommandContext& c) -> std::string {
        if (!c.player) return fail(c, text("cmd.needs_character"));
        auto& state = c.player->get_or_add<GmState>();
        if (state.return_to && !map_exists(state.return_to->map_id)) state.return_to.reset();  // a dungeon that closed
        if (!state.return_to) return fail(c, text("volver.nowhere"));
        const Position to = *state.return_to;
        state.return_to.reset();
        teleport(*c.player, to);
        return text("tele.ok", {format_position(to)});
    });

    // -------------------------------------------------- kick, freeze (online)
    register_command("expulsar", "character.kick", 1, "", [this, usage, fail](CommandContext& c) -> std::string {
        if (c.args.size() < 2) return usage(c);
        Player* target = world_.find_player_by_name(c.args[0]);
        if (!target) return fail(c, text("cmd.not_online", {c.args[0]}));
        set_audit_target(target->account_id, target->guid().raw);
        if (!outranks(c, *target)) return fail(c, text("cmd.target_rank"));
        std::string output;
        auto reason = reason_from(c, 1, output);
        if (!reason) return output;
        const std::string name = target->name;
        const auto account = target->account_id;
        send_sanction_notice(world_, *target, kWireKick, *reason, 0);
        if (auto* accounts = world_.services().get<IAccounts>()) {
            accounts->kick_account(account, SessionCloseReason::KICKED);
        } else if (Session* session = world_.find_session(target->session_id)) {
            ByteBuffer payload;
            payload.write_u8(static_cast<std::uint8_t>(SessionCloseReason::KICKED));
            session->send({Opcode::SMSG_SESSION_CLOSED, std::move(payload)});
            session->request_close();
        }
        world_.events().publish(AccountSanctioned{account, kWireKick});
        metrics().increment("sanctions_total.kick.manual");
        log::info("sanction.applied", {{"kind", "kick"}, {"automatic", false}, {"duration_minutes", 0}});
        return text("expulsar.ok", {name});
    });

    register_command("congelar", "character.freeze", 1, "", [this, usage, fail](CommandContext& c) -> std::string {
        if (c.args.size() < 2) return usage(c);
        Player* target = world_.find_player_by_name(c.args[0]);
        if (!target) return fail(c, text("cmd.not_online", {c.args[0]}));
        set_audit_target(target->account_id, target->guid().raw);
        if (!outranks(c, *target)) return fail(c, text("cmd.target_rank"));
        std::string output;
        auto reason = reason_from(c, 1, output);
        if (!reason) return output;
        target->get_or_add<GmState>().frozen = true;
        send_frozen(world_, *target, true);
        send_gm_message(*target, kMsgWarning, text("congelar.player", {*reason}));
        return text("congelar.ok", {target->name});
    });

    register_command("descongelar", "character.freeze", 1, "", [this, usage, fail](CommandContext& c) -> std::string {
        if (c.args.size() != 1) return usage(c);
        Player* target = world_.find_player_by_name(c.args[0]);
        if (!target) return fail(c, text("cmd.not_online", {c.args[0]}));
        set_audit_target(target->account_id, target->guid().raw);
        target->get_or_add<GmState>().frozen = false;
        send_frozen(world_, *target, false);
        return text("descongelar.ok", {target->name});
    });

    // ----------------------------------------------- sanctions through 01 ---
    // Online or offline: the character is looked up, then 01 checks the
    // permission and the target's level, writes, audits and kicks (R31-R39).
    auto sanction = [this, fail](CommandContext& c, SanctionKind kind, std::int64_t seconds,
                                 std::string reason) -> std::string {
        auto* accounts = world_.services().get<IAccounts>();
        if (!accounts) return fail(c, text("cmd.no_service"));
        const std::uint32_t actor = c.session ? c.session->account_id() : 0;
        const std::string name = c.args[0];
        find_character(name, [this, reply = reply_later(), actor, kind, seconds, reason, name](
                                 std::optional<CharacterRef> ref) {
            if (!ref) return reply(text("cmd.not_found", {name}), false);
            set_audit_target(ref->account_id, ref->guid);
            auto* accounts = world_.services().get<IAccounts>();
            if (!accounts) return reply(text("cmd.no_service"), false);
            SanctionRequest request{actor, ref->account_id, kind, seconds, reason, ""};
            const std::int64_t ends_at = seconds > 0 ? now_unix() + seconds : 0;
            const std::uint64_t guid = ref->guid;
            const std::string target_name = ref->name;
            accounts->sanction(request, [this, reply, kind, seconds, reason, ends_at, guid, target_name,
                                         account = ref->account_id](SanctionResult result) {
                if (result != SanctionResult::ok) {
                    return reply(text(std::string("sanction.") + result_name(result)), false);
                }
                const std::uint8_t wire = kind == SanctionKind::mute         ? kWireMute
                                          : kind == SanctionKind::suspension ? kWireSuspension
                                                                             : kWireBan;
                if (Player* online = world_.find_player(ObjectGuid{guid})) {
                    send_sanction_notice(world_, *online, wire, reason, ends_at);
                }
                world_.events().publish(AccountSanctioned{account, wire});
                metrics().increment(std::string("sanctions_total.") + sanction_name(kind) + ".manual");
                log::info("sanction.applied", {{"kind", sanction_name(kind)},
                                               {"automatic", false},
                                               {"duration_minutes", seconds / 60}});
                reply(text(std::string("sanction.ok.") + sanction_name(kind), {target_name}));
            });
        });
        return "";
    };

    register_command("silenciar", "account.mute", 1, "", [this, usage, sanction](CommandContext& c) -> std::string {
        if (c.args.size() < 3) return usage(c);
        auto minutes = parse_number(c.args[1], 1, 30 * 24 * 60);
        if (!minutes) return usage(c);
        std::string output;
        auto reason = reason_from(c, 2, output);
        if (!reason) return output;
        return sanction(c, SanctionKind::mute, *minutes * 60, *reason);
    });

    register_command("suspender", "account.suspend", 1, "", [this, usage, sanction](CommandContext& c) -> std::string {
        if (c.args.size() < 3) return usage(c);
        auto seconds = parse_duration_seconds(c.args[1]);
        if (!seconds || *seconds <= 0) return usage(c);
        std::string output;
        auto reason = reason_from(c, 2, output);
        if (!reason) return output;
        return sanction(c, SanctionKind::suspension, *seconds, *reason);
    });

    register_command("banear cuenta", "account.ban", 2, "", [this, usage, sanction](CommandContext& c) -> std::string {
        if (c.args.size() < 2) return usage(c);
        std::string output;
        auto reason = reason_from(c, 1, output);
        if (!reason) return output;
        return sanction(c, SanctionKind::ban, 0, *reason);
    });

    register_command("banear ip", "ip.ban", 2, "", [this, usage, sanction](CommandContext& c) -> std::string {
        if (c.args.size() < 3) return usage(c);
        std::int64_t seconds = 0;
        if (c.args[1] != "permanente") {
            auto parsed = parse_duration_seconds(c.args[1]);
            if (!parsed || *parsed <= 0) return usage(c);
            seconds = *parsed;
        }
        std::string output;
        auto reason = reason_from(c, 2, output);
        if (!reason) return output;
        return sanction(c, SanctionKind::ip_ban, seconds, *reason);
    });

    // .desilenciar and .desbanear: 01 lifts and audits.
    auto lift = [this, usage, fail](CommandContext& c, bool mute) -> std::string {
        if (c.args.size() != 1) return usage(c);
        if (!world_.services().get<IAccounts>()) return fail(c, text("cmd.no_service"));
        const std::uint32_t actor = c.session ? c.session->account_id() : 0;
        const std::string name = c.args[0];
        find_character(name, [this, reply = reply_later(), actor, mute, name](std::optional<CharacterRef> ref) {
            if (!ref) return reply(text("cmd.not_found", {name}), false);
            set_audit_target(ref->account_id, ref->guid);
            auto* accounts = world_.services().get<IAccounts>();
            if (!accounts) return reply(text("cmd.no_service"), false);
            auto done = [this, reply, target_name = ref->name, mute](SanctionResult result) {
                if (result != SanctionResult::ok) return reply(text(std::string("sanction.") + result_name(result)), false);
                reply(text(mute ? "desilenciar.ok" : "desbanear.ok", {target_name}));
            };
            if (mute) {
                accounts->lift_mute(actor, ref->account_id, done);
            } else {
                accounts->lift_sanctions(actor, ref->account_id, done);
            }
        });
        return "";
    };
    register_command("desilenciar", "account.mute", 1, "", [lift](CommandContext& c) { return lift(c, true); });
    register_command("desbanear", "account.unban", 2, "", [lift](CommandContext& c) { return lift(c, false); });

    // .avisar: 19's own table (account_warning); first step of the ladder.
    register_command("avisar", "account.warn", 1, "", [this, usage](CommandContext& c) -> std::string {
        if (c.args.size() < 2) return usage(c);
        std::string output;
        auto reason = reason_from(c, 1, output);
        if (!reason) return output;
        const std::uint32_t actor = c.session ? c.session->account_id() : 0;
        const std::uint8_t actor_level = c.access_level;
        const std::string name = c.args[0];
        find_character(name, [this, reply = reply_later(), actor, actor_level, reason = *reason,
                              name](std::optional<CharacterRef> ref) {
            if (!ref) return reply(text("cmd.not_found", {name}), false);
            set_audit_target(ref->account_id, ref->guid);
            struct Result {
                bool denied = false;
            };
            auto result = std::make_shared<Result>();
            const auto now = now_unix();
            const auto expires = now + static_cast<std::int64_t>(rules_.ladder_window_days) * 86400;
            const auto realm = static_cast<std::int64_t>(world_.settings().realm_id);
            const auto account = ref->account_id;
            world_.auth_db().post(
                [account, actor, actor_level, reason, now, expires, realm, result](db::Database& db) {
                    // R5 also for offline targets: the level comes from the auth DB.
                    auto level = db.prepare(
                        "SELECT MAX(COALESCE((SELECT MAX(access_level) FROM account_access"
                        " WHERE account_id = ?1 AND realm_id IN (?2, -1)), 0), access_level) FROM account WHERE id = ?1");
                    level.bind(1, static_cast<std::int64_t>(account)).bind(2, realm);
                    if (level.step() && level.column_int(0) >= actor_level) {
                        result->denied = true;
                        return;
                    }
                    level.reset();
                    db.prepare("INSERT INTO account_warning (account_id, created_at, issued_by, player_reason,"
                               " expires_for_ladder_at) VALUES (?1, ?2, ?3, ?4, ?5)")
                        .bind(1, static_cast<std::int64_t>(account))
                        .bind(2, now)
                        .bind(3, static_cast<std::int64_t>(actor))
                        .bind(4, reason)
                        .bind(5, expires)
                        .run();
                },
                [this, reply, result, reason, account, actor, guid = ref->guid, target_name = ref->name] {
                    audit(actor, "account.warn", account, guid, !result->denied,
                          {{"command", "avisar"}, {"result", result->denied ? "denied" : "ok"}});
                    if (result->denied) return reply(text("cmd.target_rank"), false);
                    if (Player* online = world_.find_player(ObjectGuid{guid})) {
                        send_sanction_notice(world_, *online, kWireWarning, reason, 0);
                        send_gm_message(*online, kMsgWarning, text("avisar.player", {reason}));
                    }
                    world_.events().publish(AccountSanctioned{account, kWireWarning});
                    metrics().increment("sanctions_total.warning.manual");
                    log::info("sanction.applied", {{"kind", "warning"}, {"automatic", false}, {"duration_minutes", 0}});
                    reply(text("avisar.ok", {target_name}));
                });
        });
        return "";
    });

    // .sanciones: history and the next step of the ladder (R27-R29).
    register_command("sanciones", "account.sanctions_view", 1, "", [this, usage](CommandContext& c) -> std::string {
        if (c.args.size() != 1) return usage(c);
        const std::string name = c.args[0];
        find_character(name, [this, reply = reply_later(), name](std::optional<CharacterRef> ref) {
            if (!ref) return reply(text("cmd.not_found", {name}), false);
            set_audit_target(ref->account_id, ref->guid);
            struct Counts {
                std::int64_t warnings = 0, warnings_window = 0, mutes = 0, mutes_window = 0;
                std::int64_t suspensions = 0, suspensions_window = 0, bans = 0, active_bans = 0, active_mutes = 0;
            };
            auto counts = std::make_shared<Counts>();
            const auto now = now_unix();
            const auto since = now - static_cast<std::int64_t>(rules_.ladder_window_days) * 86400;
            const auto account = static_cast<std::int64_t>(ref->account_id);
            world_.auth_db().post(
                [counts, account, now, since](db::Database& db) {
                    auto w = db.prepare("SELECT COUNT(*), COALESCE(SUM(expires_for_ladder_at > ?2), 0)"
                                        " FROM account_warning WHERE account_id = ?1");
                    w.bind(1, account).bind(2, now);
                    if (w.step()) counts->warnings = w.column_int(0), counts->warnings_window = w.column_int(1);
                    auto m = db.prepare("SELECT COUNT(*), COALESCE(SUM(created_at >= ?2), 0),"
                                        " COALESCE(SUM(active = 1 AND expires_at > ?3), 0) FROM account_mute WHERE account_id = ?1");
                    m.bind(1, account).bind(2, since).bind(3, now);
                    if (m.step()) {
                        counts->mutes = m.column_int(0);
                        counts->mutes_window = m.column_int(1);
                        counts->active_mutes = m.column_int(2);
                    }
                    auto b = db.prepare("SELECT COALESCE(SUM(kind = 1), 0), COALESCE(SUM(kind = 1 AND created_at >= ?2), 0),"
                                        " COALESCE(SUM(kind = 2), 0), COALESCE(SUM(active = 1), 0) FROM account_ban WHERE account_id = ?1");
                    b.bind(1, account).bind(2, since);
                    if (b.step()) {
                        counts->suspensions = b.column_int(0);
                        counts->suspensions_window = b.column_int(1);
                        counts->bans = b.column_int(2);
                        counts->active_bans = b.column_int(3);
                    }
                },
                [this, reply, counts, target_name = ref->name] {
                    // R28: one step per sanction in the window; the next one is proposed.
                    const auto done = counts->warnings_window + counts->mutes_window + counts->suspensions_window +
                                      counts->bans;
                    const auto steps = static_cast<std::int64_t>(rules_.ladder_names.size());
                    const auto next = std::min<std::int64_t>(done, steps - 1);
                    reply(text("sanciones.summary",
                               {target_name, std::to_string(counts->warnings), std::to_string(counts->mutes),
                                std::to_string(counts->suspensions), std::to_string(counts->bans),
                                text(counts->active_mutes > 0 ? "common.yes" : "common.no"),
                                text(counts->active_bans > 0 ? "common.yes" : "common.no"),
                                steps > 0 ? rules_.ladder_names[static_cast<std::size_t>(next)] : std::string()}));
                });
        });
        return "";
    });

    // ------------------------------------------------------ info, announce
    register_command("info", "character.info", 1, "", [this, usage](CommandContext& c) -> std::string {
        if (c.args.size() != 1) return usage(c);
        const std::string name = c.args[0];
        find_character(name, [this, reply = reply_later(), name](std::optional<CharacterRef> ref) {
            if (!ref) return reply(text("cmd.not_found", {name}), false);
            set_audit_target(ref->account_id, ref->guid);
            std::size_t open_tickets = 0;
            for (const auto& [id, t] : tickets_) {
                if (t.account_id == ref->account_id && t.status != TicketStatus::closed) ++open_tickets;
            }
            // R13: never email, username, IP or anything personal.
            reply(text("info.summary", {ref->name, std::to_string(ref->level), std::to_string(ref->race_id),
                                        std::to_string(ref->class_id), format_position(ref->position),
                                        text(ref->online ? "common.yes" : "common.no"),
                                        std::to_string(ref->account_id), std::to_string(open_tickets)}));
        });
        return "";
    });

    register_command("anunciar", "server.announce", 2, "", [this, usage](CommandContext& c) -> std::string {
        if (c.args.empty()) return usage(c);
        const std::string message = text("anunciar.format", {clean_text(join(c.args, 0))});
        world_.for_each_player([&](Player& p) { send_gm_message(p, kMsgAnnouncement, message); });
        return text("anunciar.ok");
    });

    register_command("revivir", "character.revive", 2, "", [this, usage, fail](CommandContext& c) -> std::string {
        if (c.args.size() != 1) return usage(c);
        Player* target = world_.find_player_by_name(c.args[0]);
        if (!target) return fail(c, text("cmd.not_online", {c.args[0]}));
        set_audit_target(target->account_id, target->guid().raw);
        auto* death = world_.services().get<IDeath>();
        if (!death) return fail(c, text("cmd.no_service"));
        if (!death->is_dead(*target)) return fail(c, text("revivir.not_dead", {target->name}));
        death->resurrect(*target, 1.0f);
        return text("revivir.ok", {target->name});
    });

    // ------------------------------------- giving things (R6, R7: by mail)
    // Each grant gets an action id, written in the audit args and in the
    // mail's correlation id, so the item can be traced back (R7).
    auto action_id = [this](CommandContext& c) {
        const std::uint64_t id = static_cast<std::uint64_t>(now_unix()) * 1000 + (world_.now_ms() % 1000);
        c.args.push_back("action_id=" + std::to_string(id));
        return id;
    };

    register_command("dar objeto", "character.give_item", 3, "",
                     [this, usage, action_id](CommandContext& c) -> std::string {
                         if (c.args.size() < 4) return usage(c);
                         auto item = parse_number(c.args[1], 1, 0xFFFFFFFF);
                         auto count = parse_number(c.args[2], 1, 1000);
                         if (!item || !count) return usage(c);
                         std::string output;
                         if (!reason_from(c, 3, output)) return output;
                         const auto id = action_id(c);
                         const std::string name = c.args[0];
                         find_character(name, [this, reply = reply_later(), name, item = *item, count = *count,
                                               id](std::optional<CharacterRef> ref) {
                             if (!ref) return reply(text("cmd.not_found", {name}), false);
                             set_audit_target(ref->account_id, ref->guid);
                             bool sent = false;
                             if (auto* mail = world_.services().get<IMail>()) {
                                 SystemMail letter;
                                 letter.receiver = ObjectGuid{ref->guid};
                                 letter.subject = "mail.gm_grant";
                                 letter.body = "mail.gm_grant_body";
                                 letter.items.push_back({static_cast<std::uint32_t>(item), static_cast<std::uint32_t>(count)});
                                 letter.correlation_id = id;
                                 sent = mail->send_system_mail(letter);
                             } else if (auto* inventory = world_.services().get<IInventory>()) {
                                 if (Player* online = world_.find_player(ObjectGuid{ref->guid})) {
                                     sent = inventory->add_item(*online, static_cast<std::uint32_t>(item),
                                                                static_cast<std::uint32_t>(count)).ok;
                                 }
                             }
                             if (!sent) return reply(text("dar.failed"), false);
                             metrics().increment("items_granted_by_gm_total", static_cast<std::uint64_t>(count));
                             reply(text("dar.objeto_ok", {std::to_string(count), std::to_string(item), ref->name,
                                                          std::to_string(id)}));
                         });
                         return "";
                     });

    register_command("dar moneda", "character.give_money", 3, "",
                     [this, usage, action_id](CommandContext& c) -> std::string {
                         if (c.args.size() < 3) return usage(c);
                         auto amount = parse_number(c.args[1], 1, 1'000'000'000);
                         if (!amount) return usage(c);
                         std::string output;
                         if (!reason_from(c, 2, output)) return output;
                         const auto id = action_id(c);
                         const std::string name = c.args[0];
                         find_character(name, [this, reply = reply_later(), name, amount = *amount,
                                               id](std::optional<CharacterRef> ref) {
                             if (!ref) return reply(text("cmd.not_found", {name}), false);
                             set_audit_target(ref->account_id, ref->guid);
                             bool sent = false;
                             if (auto* mail = world_.services().get<IMail>()) {
                                 SystemMail letter;
                                 letter.receiver = ObjectGuid{ref->guid};
                                 letter.subject = "mail.gm_grant";
                                 letter.body = "mail.gm_grant_body";
                                 letter.money = static_cast<std::uint64_t>(amount);
                                 letter.correlation_id = id;
                                 sent = mail->send_system_mail(letter);
                             } else if (auto* money = world_.services().get<IMoney>()) {
                                 if (Player* online = world_.find_player(ObjectGuid{ref->guid})) {
                                     sent = money->modify_money(*online, amount, MoneyReason::gm);
                                 }
                             }
                             if (!sent) return reply(text("dar.failed"), false);
                             metrics().increment("money_granted_by_gm_total", static_cast<std::uint64_t>(amount));
                             reply(text("dar.moneda_ok", {std::to_string(amount), ref->name, std::to_string(id)}));
                         });
                         return "";
                     });

    register_command("dar nivel", "character.give_level", 3, "", [this, usage, fail](CommandContext& c) -> std::string {
        if (c.args.size() < 3) return usage(c);
        Player* target = world_.find_player_by_name(c.args[0]);
        if (!target) return fail(c, text("cmd.not_online", {c.args[0]}));
        set_audit_target(target->account_id, target->guid().raw);
        auto* experience = world_.services().get<IExperience>();
        if (!experience) return fail(c, text("cmd.no_service"));
        auto level = parse_number(c.args[1], 1, experience->max_level());
        if (!level) return usage(c);
        std::string output;
        if (!reason_from(c, 2, output)) return output;
        experience->set_level(*target, static_cast<std::uint8_t>(*level));
        return text("dar.nivel_ok", {target->name, std::to_string(*level)});
    });

    // ----------------------------------------------------- Brechas (18 R25)
    register_command("batalla repetir", "battle.replay", 3, "", [this, usage, fail](CommandContext& c) -> std::string {
        if (c.args.size() != 1) return usage(c);
        auto battle = parse_number(c.args[0], 1, 0xFFFFFFFF);
        if (!battle) return usage(c);
        auto* breaches = world_.services().get<IBreaches>();
        if (!breaches) return fail(c, text("cmd.no_service"));
        breaches->replay_battle(static_cast<std::uint32_t>(*battle),
                                [this, reply = reply_later(), id = std::to_string(*battle)](bool found, bool match) {
                                    if (!found) return reply(text("batalla.not_found", {id}), false);
                                    reply(text(match ? "batalla.match" : "batalla.mismatch", {id}), match);
                                });
        return "";
    });

    register_ticket_commands();
}

}  // namespace tf::moderation
