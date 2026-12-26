// System 19 · GM y moderación (docs/sistemas/19-gm-y-moderacion.md).
//
// Moderation is the single service of this system:
//   - ICommands: the registry of dot commands (".ir Aldara"), with the
//     permission each one needs. Lines come from 14 (chat) and from the server
//     console. Levels, permissions, sanctions and the audit table are 01's
//     (IAccounts); 19 decides which permission each command needs, checks the
//     target's level (R5), the reason (R6), and writes one audit row per
//     command run or denied (R33).
//   - IModeration: GM mode, invisibility and frozen players for 05/21, and
//     system tickets for 14.
//   - Help tickets (kept in memory while alive, like the TicketMgr of the WoW
//     emulators, and written on the DB worker), player reports and the child
//     safety protocol.
//
// The code is split by topic: moderation.cpp (registry, execution, audit),
// commands.cpp (the built-in commands) and tickets.cpp (tickets and reports).
#pragma once

#include "common/packet.hpp"
#include "game/core/contracts/s19_moderation.hpp"
#include "game/core/entity.hpp"

#include <nlohmann/json.hpp>

#include <chrono>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace tf {

class World;
class Session;
struct CharacterPart;

namespace moderation {

// Per-character GM state (character_gm_state).
struct GmState : Component {
    bool gm_mode = false;
    bool visible = true;
    bool frozen = false;
    bool immortal = false;
    float speed = 1.0f;
    std::optional<Position> return_to;  // before the last .ir / .tele
};

struct CommandInfo {
    std::string name;  // without the dot; may have a subcommand ("dar objeto")
    std::string permission;
    std::uint8_t min_level = 1;  // used if the permission is not in auth.access_permission
    std::string help;
    bool requires_reason = false;
    CommandHandler handler;
};

struct TicketCategory {
    std::string code;
    std::uint8_t priority = 0;
    std::uint32_t retention_days = 90;
    bool child_safety = false;
};

struct Rules {
    std::vector<TicketCategory> ticket_categories;  // in GmTicketCategory order
    std::vector<TicketCategory> report_categories;  // in ReportCategory order (priority unused)
    std::size_t ticket_min_text = 10;
    std::size_t ticket_max_text = 1000;
    std::uint32_t tickets_per_account_per_day = 3;
    std::uint32_t status_request_seconds = 10;
    std::uint32_t evidence_days = 90;
    std::uint32_t unassigned_alert_minutes = 15;
    std::uint32_t reports_per_hour = 10;
    std::size_t report_max_comment = 200;
    std::uint32_t report_duplicate_minutes = 60;
    std::size_t min_reason = 10;
    std::uint32_t summon_expires_seconds = 60;
    std::uint32_t ladder_window_days = 180;
    std::vector<std::string> ladder_names;  // step 1..N
};

enum class TicketStatus : std::uint8_t { open = 0, assigned = 1, answered = 2, escalated = 3, closed = 4 };

struct Ticket {
    std::uint32_t id = 0;
    std::uint64_t character_guid = 0;
    std::uint32_t account_id = 0;
    std::uint8_t category = 0;  // index into Rules::ticket_categories
    std::uint8_t priority = 0;
    std::string text;
    Position position;
    TicketStatus status = TicketStatus::open;
    std::uint32_t assigned_to = 0;  // account id, 0 = nobody
    std::string response;
    bool response_delivered = false;
    std::string internal_comment;
    bool need_more_help = false;
    std::uint32_t view_count = 0;
    std::int64_t created_at = 0;
    std::int64_t updated_at = 0;
    std::int64_t closed_at = 0;
    std::int64_t first_response_at = 0;
    std::int64_t hold_evidence_until = 0;  // 0 = none / while open
    bool opened_by_system = false;          // auto_report, child safety from a report
    bool unassigned_alert_sent = false;     // runtime only
};

// A character found by name, online or in the characters table.
struct CharacterRef {
    std::uint64_t guid = 0;  // raw ObjectGuid
    std::uint32_t account_id = 0;
    std::string name;
    std::uint8_t level = 0, race_id = 0, class_id = 0;
    Position position;
    bool online = false;
};

class Moderation final : public ICommands, public IModeration {
public:
    explicit Moderation(World& world);

    // install(): rules and command data, permission catalogue, open tickets.
    bool load(std::string& error);
    void register_builtin_commands();  // commands.cpp
    void register_ticket_commands();   // tickets.cpp (.ticket ..., .reportes)
    void register_opcodes();           // tickets.cpp
    void subscribe_events();           // tickets.cpp
    CharacterPart character_part();    // tickets.cpp
    void update(std::chrono::milliseconds elapsed);

    // ICommands
    void register_command(std::string name, std::string permission, std::uint8_t min_access_level, std::string help,
                          CommandHandler handler) override;
    bool execute(std::string_view line, CommandContext& context, std::string& output) override;
    bool has_permission(std::uint8_t access_level, std::string_view permission) const override;

    // IModeration
    bool is_gm_mode(const Player& player) const override;
    bool can_see(const Player& viewer, const Player& target) const override;
    bool is_frozen(const Player& player) const override;
    bool is_immortal(const Player& player) const override;
    float speed_factor(const Player& player) const override;
    std::uint32_t open_system_ticket(std::string_view category, std::uint32_t account_id, std::uint64_t character_guid,
                                     std::string_view text) override;

    // Where console answers go (stdout by default; tests capture them).
    void set_console_output(std::function<void(std::string_view)> out) { console_output_ = std::move(out); }

    // For tests and tools.
    const Ticket* find_ticket(std::uint32_t id) const;
    const Rules& rules() const { return rules_; }

private:
    // --- moderation.cpp: helpers shared by every topic ---
    std::int64_t now_unix() const;
    std::uint8_t level_of(const Session& session) const;
    std::uint8_t level_of(const Player& player) const;
    bool allowed(const CommandContext& context, const CommandInfo& command) const;
    const CommandInfo* find_command(const std::vector<std::string>& words, std::size_t& used) const;
    std::string text(std::string_view key, std::initializer_list<std::string> args = {}) const;
    void send_command_result(std::uint64_t session_id, std::string_view command, std::uint8_t result,
                             std::string_view text);
    // actor: account id, 0 = console; system actions use audit_system (-1).
    void audit_system(std::string_view permission, std::uint32_t target_account, std::uint64_t target_guid,
                      const nlohmann::json& detail);
    void audit(std::uint32_t actor, std::string_view permission, std::uint32_t target_account,
               std::uint64_t target_guid, bool allowed, const nlohmann::json& detail);
    void send_gm_message(const Player& player, std::uint8_t kind, std::string_view text);
    void alert_staff(std::uint8_t min_level, std::string_view text);

    // A reply that arrives after execute() returned (DB lookups, 01's sanctions).
    struct Reply {
        Moderation* self = nullptr;
        std::uint64_t session_id = 0;  // 0 = console
        std::string command;
        void operator()(std::string_view text, bool ok = true) const;
    };
    Reply reply_later() const;

    // Finds a character online or, if not, in the characters table (async).
    void find_character(const std::string& name, std::function<void(std::optional<CharacterRef>)> done);
    // R6: the reason from argument `from` on, or nullopt (and context.failed) if too short.
    std::optional<std::string> reason_from(CommandContext& context, std::size_t from, std::string& output) const;
    // R5: nobody acts on a level equal or higher than their own.
    bool outranks(const CommandContext& context, const Player& target) const;
    void teleport(Player& player, const Position& to);
    // Dungeon copies (25) open and close: their map may not be there.
    bool map_exists(std::uint32_t map_id) const;

    // --- tickets.cpp ---
    std::uint32_t create_ticket(Ticket ticket);
    void persist(const Ticket& ticket);
    void change_status(Ticket& ticket, TicketStatus to, std::uint32_t actor);
    void deliver_response(Ticket& ticket);
    void child_safety_alert(const Ticket& ticket, std::string_view source);
    Ticket* open_ticket_of(std::uint64_t character_guid);
    std::uint16_t queue_position(const Ticket& ticket) const;
    std::vector<const Ticket*> queue() const;
    void forget_if_done(std::uint32_t id);

    World& world_;
    std::function<void(std::string_view)> console_output_;
    Rules rules_;
    std::int64_t start_unix_ = 0;
    nlohmann::json texts_;

    std::map<std::string, CommandInfo, std::less<>> commands_;
    std::map<std::string, std::string, std::less<>> aliases_;              // alias -> command name
    std::map<std::string, nlohmann::json, std::less<>> command_data_;      // commands.json by name
    std::set<std::string, std::less<>> permission_catalog_;                // auth.access_permission
    std::map<std::uint8_t, std::set<std::string, std::less<>>> level_permissions_;  // cumulative

    std::string current_command_;  // while execute() runs (for reply_later)
    std::uint64_t current_session_ = 0;
    std::uint32_t audit_target_account_ = 0;  // set by handlers for the audit row
    std::uint64_t audit_target_guid_ = 0;
    void set_audit_target(std::uint32_t account_id, std::uint64_t guid) {
        audit_target_account_ = account_id;
        audit_target_guid_ = guid;
    }

    // Tickets alive in memory: open ones and those with an undelivered response.
    std::map<std::uint32_t, Ticket> tickets_;
    std::uint32_t next_ticket_id_ = 1;
    std::unordered_map<std::uint32_t, std::deque<std::int64_t>> tickets_by_account_today_;
    std::unordered_map<std::uint64_t, std::uint64_t> last_status_request_ms_;  // guid -> world ms

    // Reports: rate limit and duplicates (runtime).
    std::unordered_map<std::uint64_t, std::deque<std::uint64_t>> reports_sent_ms_;                 // reporter -> times
    std::map<std::pair<std::uint64_t, std::uint64_t>, std::uint64_t> last_report_ms_;              // (reporter, target)
    std::map<std::pair<std::uint64_t, std::uint64_t>, std::int64_t> kill_trade_alerted_;           // (a, b) -> unix

    // .traer waiting for the player's answer: target guid -> (gm guid, expires at world ms).
    struct PendingSummon {
        std::uint64_t gm_guid = 0;
        std::uint64_t expires_ms = 0;
    };
    std::unordered_map<std::uint64_t, PendingSummon> pending_summons_;
};

}  // namespace moderation
}  // namespace tf
