// Protocol message identifiers (like the WoW emulators: CMSG = client to
// server, SMSG = server to client). The full list grows with the specs in
// docs/sistemas/.
#pragma once

#include <cstdint>

namespace tf {

enum class Opcode : std::uint16_t {
    // Connection
    CMSG_PING = 0x0001,
    SMSG_PONG = 0x0002,

    // Session (worldserver handshake with the authserver token)
    CMSG_AUTH_SESSION = 0x0010,
    SMSG_AUTH_RESPONSE = 0x0011,

    // Character selection
    CMSG_CHAR_ENUM = 0x0020,
    SMSG_CHAR_ENUM = 0x0021,
    CMSG_PLAYER_LOGIN = 0x0030,
    SMSG_LOGIN_VERIFY_WORLD = 0x0031,
    CMSG_LOGOUT_REQUEST = 0x0040,
    SMSG_LOGOUT_COMPLETE = 0x0041,
};

const char* opcode_name(Opcode opcode);

}  // namespace tf
