// A game system = one spec of docs/sistemas/ (s05_combat, s10_inventory...).
//
// Each lives in server/src/game/systems/sNN_name/ and has a system.cpp that
// defines exactly one factory:
//
//     namespace tf::systems { std::unique_ptr<System> make_sNN_name(); }
//
// CMake finds every systems/*/system.cpp and generates the list that creates
// them (build/generated/systems_registry.cpp): adding a system never edits a
// shared file. Systems are installed in folder order, but must not depend on
// it: ask for other systems' services when you use them, not in install().
#pragma once

#include <chrono>
#include <string_view>

namespace tf {

class World;

class System {
public:
    virtual ~System() = default;
    virtual std::string_view name() const = 0;
    // Register opcode handlers, subscribe to events, provide services, add
    // CharacterParts, load content. Return false to abort startup (log why).
    virtual bool install(World& world) = 0;
    // Called every world tick after the sessions handled their packets.
    virtual void update(World& /*world*/, std::chrono::milliseconds /*elapsed*/) {}
    // Called once at shutdown, before the final saves.
    virtual void shutdown(World& /*world*/) {}
};

}  // namespace tf
