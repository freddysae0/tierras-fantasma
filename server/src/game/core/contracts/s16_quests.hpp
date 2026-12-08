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
};

class IQuests {
public:
    virtual ~IQuests() = default;
    virtual bool is_quest_complete(const Player& player, std::uint32_t quest_id) const = 0;
    virtual bool has_quest(const Player& player, std::uint32_t quest_id) const = 0;
};

}  // namespace tf
