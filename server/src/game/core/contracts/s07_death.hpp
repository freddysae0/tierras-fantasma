// Contract of system 07 (docs/sistemas/07-muerte-y-resurreccion.md). The owner system implements it and
// provides it in install(); others get it from world.services().get<IDeath>().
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

class IDeath {
public:
    virtual ~IDeath() = default;
    // Called by 05 when a player's health reaches 0.
    virtual void kill_player(Player& player, ObjectGuid killer) = 0;
    virtual bool is_ghost(const Player& player) const = 0;  // ánima
    virtual void resurrect(Player& player, float health_fraction) = 0;

    // --- Added by 07 itself. Default bodies so fakes written against the
    // first version of this contract keep compiling; the owner overrides all.
    enum class State : std::uint8_t { alive = 0, corpse = 1, ghost = 2 };
    virtual State death_state(const Player& /*player*/) const { return State::alive; }
    // 07, R6: the living neither see nor hear a ghost; ghosts perceive each
    // other (21 visibility, 14 chat nearby, 20 announcements).
    virtual bool is_hidden_from(const Player& target, const Player& viewer) const {
        return is_ghost(target) && !is_ghost(viewer);
    }
    // Where the body lies, also after releasing the spirit; nothing if alive.
    // 06: resurrection spells are cast on it, not on the spirit (R11).
    virtual std::optional<Position> corpse_position(const Player& /*player*/) const { return std::nullopt; }
    // Corpse or ghost: cannot move (corpse), attack, cast, trade or interact.
    virtual bool is_dead(const Player& player) const { return death_state(player) != State::alive; }
    // 06 calls it when a resurrection spell finishes on a dead ally: the dead
    // player gets SMSG_RESURRECT_REQUEST (60 s) and accepts it with
    // CMSG_RESURRECT_RESPONSE. False if the target is not dead or the caster is.
    virtual bool request_resurrect(Player& /*target*/, const Player& /*caster*/, std::uint32_t /*spell_id*/,
                                   float /*health_fraction*/, float /*mana_fraction*/) {
        return false;
    }
    // 21: movement speed of ghosts (x1.25); 1 otherwise.
    virtual float movement_speed_multiplier(const Player& /*player*/) const { return 1.0f; }
    // Debilidad del retorno: 03 multiplies primary stats, 05 the damage done.
    virtual float primary_stat_multiplier(const Player& /*player*/) const { return 1.0f; }
    virtual float damage_done_multiplier(const Player& /*player*/) const { return 1.0f; }
    // Aliento del retorno (R16): 05/06 reject damage and control from players
    // while true, and call break_return_breath when the protected one acts hostile.
    virtual bool is_protected_from_players(const Player& /*player*/) const { return false; }
    virtual void break_return_breath(Player& /*player*/) {}
};

}  // namespace tf
