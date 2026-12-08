// Opcodes per second and per session, with a policy when exceeded
// (docs/sistemas/23-protocolo-de-red.md R21), like antidos_opcode_policies of
// AzerothCore. Loaded from server/data/s23_network/opcode_limits.json:
//
//   { "default": { "per_second": 100, "policy": "kick" },
//     "opcodes": { "CMSG_PING": { "per_second": 4, "policy": "drop" } } }
//
// It is the general safety net over the systems' own rate limits.
#pragma once

#include "common/opcodes.hpp"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

namespace tf::network {

enum class LimitPolicy : std::uint8_t {
    log,   // log it and process the packet anyway
    drop,  // drop the packet
    kick,  // close the session with PROTOCOL_ERROR
};

const char* limit_policy_name(LimitPolicy policy);

struct OpcodeLimit {
    std::uint32_t per_second = 100;
    LimitPolicy policy = LimitPolicy::kick;
};

class OpcodeLimits {
public:
    // Parses the JSON; problems (unknown opcode name, bad policy...) go to errors.
    static OpcodeLimits parse(const nlohmann::json& data, std::vector<std::string>& errors);

    const OpcodeLimit& limit_for(Opcode opcode) const;

private:
    OpcodeLimit default_;
    std::unordered_map<std::uint16_t, OpcodeLimit> per_opcode_;
};

// Counts packets per opcode in the current second for one session.
class OpcodeCounter {
public:
    // Returns how many packets of this opcode arrived in now_ms's second, this one included.
    std::uint32_t count(Opcode opcode, std::uint64_t now_ms);

private:
    std::uint64_t second_ = 0;
    std::unordered_map<std::uint16_t, std::uint32_t> counts_;
};

}  // namespace tf::network
