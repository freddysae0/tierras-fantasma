// Contract of system 02 (docs/sistemas/02-personajes.md). The owner system implements it and
// provides it in install(); others get it from world.services().get<ICharacters>().
// Adding a method is fine (implement it in the owner, fake it in tests);
// changing or removing one breaks other systems: avoid it.
#pragma once

#include "common/opcodes.hpp"
#include "game/core/entity.hpp"

#include <cstdint>

namespace tf {

// LPC appearance chosen at creation (CMSG_CHAR_CREATE). Public component:
// system 21 reads it for SMSG_OBJECT_CREATE. 02 fills it when the character
// enters the world; nobody else writes it.
struct Appearance : Component {
    std::uint8_t body_type = 0;
    std::uint8_t skin_tone = 0;
    std::uint8_t head = 0;
    std::uint8_t hair_style = 0;
    std::uint8_t hair_color = 0;
    std::uint8_t beard = 0;  // 0 = no beard
};

class ICharacters {
public:
    virtual ~ICharacters() = default;
    // True during the logout countdown (R38): 21 rejects movement intents and
    // other systems reject actions while it lasts.
    virtual bool is_logging_out(const Player& player) const = 0;
    // Stops the countdown and sends SMSG_LOGOUT_CANCEL_ACK (no-op if not logging out).
    virtual void cancel_logout(Player& player, LogoutCancelReason reason) = 0;
    // Saves the character and sends it back to the character screen right now
    // (GM kick, forced rename). The Player is gone after this call.
    virtual void logout_now(Player& player) = 0;
};

}  // namespace tf
