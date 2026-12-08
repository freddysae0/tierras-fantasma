// Contract of system 13 (docs/sistemas/13-profesiones-y-fabricacion.md). The owner system implements it and
// provides it in install(); others get it from world.services().get<IProfessions>().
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

class IProfessions {
public:
    virtual ~IProfessions() = default;
    virtual std::uint16_t skill(const Player& player, std::uint32_t skill_id) const = 0;  // 0 = not learned
    virtual bool knows_recipe(const Player& player, std::uint32_t recipe_id) const = 0;
};

}  // namespace tf
