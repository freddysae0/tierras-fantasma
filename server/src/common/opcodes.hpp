// GENERADO por tools/protocol/gen.py a partir de shared/protocol/opcodes.json. No lo edites a mano.
#pragma once

#include <cstdint>

namespace tf {

constexpr std::uint32_t kProtocolVersion = 1;

enum class Opcode : std::uint16_t {
    CMSG_PING = 0x0001,  // sequence:u32
    SMSG_PONG = 0x0002,  // sequence:u32
    CMSG_AUTH_SESSION = 0x0010,  // sin campos
    SMSG_AUTH_RESPONSE = 0x0011,  // sin campos
    CMSG_CHAR_ENUM = 0x0020,  // sin campos
    SMSG_CHAR_ENUM = 0x0021,  // sin campos
    CMSG_PLAYER_LOGIN = 0x0030,  // sin campos
    SMSG_LOGIN_VERIFY_WORLD = 0x0031,  // sin campos
    CMSG_LOGOUT_REQUEST = 0x0040,  // sin campos
    SMSG_LOGOUT_COMPLETE = 0x0041,  // sin campos
};

// Minimum session state, as declared in opcodes.json:
// 0 = unauthenticated, 1 = authenticated, 2 = in_world.
inline constexpr std::uint8_t opcode_min_state(Opcode opcode) {
    switch (opcode) {
        case Opcode::CMSG_PING: return 0;
        case Opcode::SMSG_PONG: return 0;
        case Opcode::CMSG_AUTH_SESSION: return 0;
        case Opcode::SMSG_AUTH_RESPONSE: return 0;
        case Opcode::CMSG_CHAR_ENUM: return 1;
        case Opcode::SMSG_CHAR_ENUM: return 1;
        case Opcode::CMSG_PLAYER_LOGIN: return 1;
        case Opcode::SMSG_LOGIN_VERIFY_WORLD: return 1;
        case Opcode::CMSG_LOGOUT_REQUEST: return 2;
        case Opcode::SMSG_LOGOUT_COMPLETE: return 2;
    }
    return 0xFF;
}

inline constexpr const char* opcode_name(Opcode opcode) {
    switch (opcode) {
        case Opcode::CMSG_PING: return "CMSG_PING";
        case Opcode::SMSG_PONG: return "SMSG_PONG";
        case Opcode::CMSG_AUTH_SESSION: return "CMSG_AUTH_SESSION";
        case Opcode::SMSG_AUTH_RESPONSE: return "SMSG_AUTH_RESPONSE";
        case Opcode::CMSG_CHAR_ENUM: return "CMSG_CHAR_ENUM";
        case Opcode::SMSG_CHAR_ENUM: return "SMSG_CHAR_ENUM";
        case Opcode::CMSG_PLAYER_LOGIN: return "CMSG_PLAYER_LOGIN";
        case Opcode::SMSG_LOGIN_VERIFY_WORLD: return "SMSG_LOGIN_VERIFY_WORLD";
        case Opcode::CMSG_LOGOUT_REQUEST: return "CMSG_LOGOUT_REQUEST";
        case Opcode::SMSG_LOGOUT_COMPLETE: return "SMSG_LOGOUT_COMPLETE";
    }
    return "UNKNOWN";
}

}  // namespace tf
