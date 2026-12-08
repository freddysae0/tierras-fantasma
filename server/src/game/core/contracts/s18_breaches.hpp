// Contract of system 18 (docs/sistemas/18-brechas-y-jcj.md). The owner system implements it and
// provides it in install(); others get it from world.services().get<IHonor>().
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

class IHonor {
public:
    virtual ~IHonor() = default;
    virtual std::uint32_t honor(const Player& player) const = 0;
    virtual void add_honor(Player& player, std::uint32_t amount) = 0;
};

}  // namespace tf
