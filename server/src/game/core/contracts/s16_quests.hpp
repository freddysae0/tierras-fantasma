// Contract of system 16 (docs/sistemas/16-misiones-y-reputacion.md). The owner system implements it and
// provides it in install(); others get it from world.services().get<IReputation>().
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

class IReputation {
public:
    virtual ~IReputation() = default;
    virtual std::int32_t reputation(const Player& player, std::uint32_t faction_id) const = 0;
    virtual void modify_reputation(Player& player, std::uint32_t faction_id, std::int32_t delta) = 0;
    // Name of the reputation tier for a value ("Neutral", "Amigo"...), from the data (R36).
    virtual std::string tier_name(std::int32_t /*value*/) const { return {}; }
};

class IQuests {
public:
    virtual ~IQuests() = default;
    virtual bool is_quest_complete(const Player& player, std::uint32_t quest_id) const = 0;
    virtual bool has_quest(const Player& player, std::uint32_t quest_id) const = 0;
    // Current 6-hour Breach cycle (aligned with the battles at 00/06/12/18 Madrid).
    virtual std::uint32_t brecha_cycle() const { return 0; }
    // Preparation bonus earned by `side` for a Breach in `cycle` with the Breach
    // tasks (R33), in percent of its base attack/defence, already capped (0..10 by default).
    // 18 reads it when it takes the battle snapshot.
    virtual float brecha_preparation_pct(std::uint32_t /*cycle*/, std::uint32_t /*brecha_id*/, Faction /*side*/) const { return 0.0f; }
};

}  // namespace tf
