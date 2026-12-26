// Contract of system 19 (docs/sistemas/19-gm-y-moderacion.md). The owner system implements it and
// provides it in install(); others get it from world.services().get<ICommands>().
// Adding a method is fine (implement it in the owner, fake it in tests);
// changing or removing one breaks other systems: avoid it.
#pragma once

#include "game/core/entity.hpp"

#include <cstdint>
#include <functional>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tf {

class Session;

// Access levels of 01: 0 player, 1 moderator, 2 GM, 3 administrator.
struct CommandContext {
    Session* session = nullptr;   // nullptr = server console
    Player* player = nullptr;     // the GM's character, if in world
    std::uint8_t access_level = 0;
    std::vector<std::string> args;
    // A handler sets it when the command could not be done (bad arguments,
    // target not found...): the audit row says "error" instead of "ok".
    bool failed = false;
};

// Result text goes back to whoever ran it (system message or console).
using CommandHandler = std::function<std::string(CommandContext&)>;

class ICommands {
public:
    virtual ~ICommands() = default;
    // name without the dot, e.g. "teleport"; permission as in 19's permission table.
    virtual void register_command(std::string name, std::string permission, std::uint8_t min_access_level,
                                  std::string help, CommandHandler handler) = 0;
    // Runs ".name args..." Returns false if it is not a command (14 then treats it as chat).
    virtual bool execute(std::string_view line, CommandContext& context, std::string& output) = 0;
    virtual bool has_permission(std::uint8_t access_level, std::string_view permission) const = 0;
};

// --- Added by system 19 ------------------------------------------------------
// ICommands::execute returns the output for the caller to show (14: a server
// message). Answers that need the database arrive later, sent by 19 itself as
// SMSG_GM_COMMAND_RESULT. With session == nullptr the line comes from the
// server console, which has kConsoleAccessLevel (above every account level)
// and gets its answers printed by 19.
// Levels, permissions, mutes, sanctions and the audit table belong to 01
// (IAccounts); 19 only decides which command needs which permission.
inline constexpr std::uint8_t kConsoleAccessLevel = 4;

// What other systems ask moderation (05 GM invulnerability, 21 GM
// invisibility and frozen players, 18/11/15 GM limits, 14 auto-reports).
class IModeration {
public:
    virtual ~IModeration() = default;
    // GM mode (.gm on): invulnerable, cannot attack players, [GM] in chat (R15).
    virtual bool is_gm_mode(const Player& player) const = 0;
    // False if `target` is an invisible GM and `viewer` is not staff (R17).
    virtual bool can_see(const Player& viewer, const Player& target) const = 0;
    // Frozen by a GM (.congelar): 21 must ignore its movement input.
    virtual bool is_frozen(const Player& player) const = 0;
    // Tests of the staff: nothing takes health from them (.inmortal), and how many
    // times faster they walk (.velocidad). The creatures fight them as anybody.
    virtual bool is_immortal(const Player& /*player*/) const { return false; }
    virtual float speed_factor(const Player& /*player*/) const { return 1.0f; }
    // Ticket opened by the server: category "auto_report" (14 R39, R25 of 19)
    // or "peligro_para_menor" (always top priority, alerts the admins).
    // `account_id`/`character_guid`: the reported player. Returns the ticket id.
    virtual std::uint32_t open_system_ticket(std::string_view category, std::uint32_t account_id,
                                             std::uint64_t character_guid, std::string_view text) = 0;
};

}  // namespace tf
