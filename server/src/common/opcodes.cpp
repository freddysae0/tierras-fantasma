#include "common/opcodes.hpp"

namespace tf {

const char* opcode_name(Opcode opcode) {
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
