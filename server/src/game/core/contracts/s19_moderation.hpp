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

}  // namespace tf
