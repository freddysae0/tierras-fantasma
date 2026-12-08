// Contract of system 17 (docs/sistemas/17-mundo-zonas-y-viaje.md). The owner system implements it and
// provides it in install(); others get it from world.services().get<IZones>().
// Adding a method is fine (implement it in the owner, fake it in tests);
// changing or removing one breaks other systems: avoid it.
#pragma once

#include "game/core/entity.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tf {

struct ZoneInfo {
    std::uint32_t zone_id = 0;
    std::string name;
    std::uint8_t min_level = 1, max_level = 1;
    Faction owner = Faction::none;  // none = contested
    bool sanctuary = false;         // no PvP at all
    bool rest_area = false;         // inn or capital
    bool capital = false;           // added by 14: the trade channel only works in capitals of your faction (R14)
};

class IZones {
public:
    virtual ~IZones() = default;
    virtual const ZoneInfo* zone_at(const Position& position) const = 0;
    virtual bool is_rest_area(const Position& position) const = 0;
    virtual bool pvp_allowed(const Player& attacker, const Player& victim) const = 0;
    // Server-side teleport (hearthstone, GM, graveyard). Publishes EntityMoved.
    virtual bool teleport(Player& player, const Position& destination) = 0;
    // Added by 18 (R7: only discovered regions can be chosen). Not pure so 17
    // keeps compiling until it overrides it; the default lets everything through.
    virtual bool region_discovered(const Player& /*player*/, std::uint32_t /*region_id*/) const { return true; }
};

}  // namespace tf
