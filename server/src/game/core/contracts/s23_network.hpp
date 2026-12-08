// Contract of system 23 · network protocol (docs/sistemas/23-protocolo-de-red.md).
//
// The world asks for INetworkGuard every tick and, if someone provides it,
// passes it to Session::update so it sees every packet before its handler
// (opcodes per second, encryption required). Without system 23 nothing filters.
#pragma once

#include "common/session.hpp"

#include <cstdint>

namespace tf {

class INetworkGuard : public PacketFilter {
public:
    // True once the connection of this session is encrypted (R29).
    virtual bool encrypted(std::uint64_t session_id) const = 0;
};

}  // namespace tf
