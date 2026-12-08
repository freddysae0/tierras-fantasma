// Contract of system 11: the trade window between players
// (docs/sistemas/11-moneda-vendedores-y-comercio.md, R15-R25).
// Items offered in a trade are locked (R17): 10 should not let the player
// move, destroy or sell more than count_item - locked_count of a template.
// Adding a method is fine (with a default body, so fakes keep compiling).
#pragma once

#include "game/core/entity.hpp"

#include <cstdint>

namespace tf {

class ITrade {
public:
    virtual ~ITrade() = default;
    virtual bool is_trading(const Player& player) const = 0;
    // How many items of this template the player has put in the trade window.
    virtual std::uint32_t locked_count(const Player& player, std::uint32_t item_entry) const = 0;
    // Closes the player's trade window, if any (e.g. 10 before a bank, 18 when teleporting).
    virtual void cancel_trade(Player& player) = 0;
};

}  // namespace tf
