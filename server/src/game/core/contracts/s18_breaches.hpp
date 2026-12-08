// Contract of system 18 (docs/sistemas/18-brechas-y-jcj.md). The owner system implements it and
// provides it in install(); others get it from world.services().get<IHonor>().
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

class IHonor {
public:
    virtual ~IHonor() = default;
    virtual std::uint32_t honor(const Player& player) const = 0;
    virtual void add_honor(Player& player, std::uint32_t amount) = 0;
    // Added by 18: season honor (reset each season, 20) and honorable kills.
    virtual std::uint32_t season_honor(const Player& player) const = 0;
    virtual std::uint32_t honorable_kills(const Player& player) const = 0;
};

// The Brechas and their owners (17 moves graveyards with them, 20 ranks factions).
struct BreachInfo {
    std::uint32_t brecha_id = 0;
    std::uint32_t region_id = 0;
    Faction owner = Faction::none;
};

class IBreaches {
public:
    virtual ~IBreaches() = default;
    virtual std::vector<BreachInfo> brechas() const = 0;
    virtual Faction owner(std::uint32_t brecha_id) const = 0;  // none = unknown Brecha
    // The cycle being chosen, locked or resolved right now (0 before the first update).
    virtual std::uint32_t current_battle_id() const = 0;
    // R25: re-runs a stored battle from its snapshot without writing and compares
    // it with the stored result. done(found, match) runs on the world thread.
    virtual void replay_battle(std::uint32_t battle_id, std::function<void(bool found, bool match)> done) = 0;
};

}  // namespace tf
