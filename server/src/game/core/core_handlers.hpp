// What the world does before any system is installed
// (docs/sistemas/23-protocolo-de-red.md):
//   - CMSG_PING -> SMSG_PONG
//   - CMSG_AUTH_SESSION: checks the one-use ticket of the authserver against
//     the auth database and moves the session to `authenticated`.
//   - Default IVisibility (whole map, no grid) and ITerrain (all walkable),
//     so systems work before 21 and 22 replace them with the real ones.
#pragma once

#include <cstdint>
#include <string>

namespace tf {

class World;

void install_core(World& world);

// sha256 hex of a ticket, as stored in auth.realm_ticket.ticket_hash.
std::string ticket_hash(const std::string& ticket_hex);

}  // namespace tf
