#include "game/systems/s23_network/opcode_limits.hpp"

#include <optional>

namespace tf::network {

namespace {

// Opcode names come from the generated header: every value that has a name.
std::optional<Opcode> opcode_by_name(const std::string& name) {
    static const std::unordered_map<std::string, Opcode> by_name = [] {
        std::unordered_map<std::string, Opcode> map;
        for (std::uint32_t value = 1; value <= 0xFFFF; ++value) {
            const auto opcode = static_cast<Opcode>(value);
            const std::string op_name = opcode_name(opcode);
            if (op_name != "UNKNOWN") map.emplace(op_name, opcode);
        }
        return map;
    }();
    auto it = by_name.find(name);
    if (it == by_name.end()) return std::nullopt;
    return it->second;
}

std::optional<OpcodeLimit> parse_limit(const nlohmann::json& entry, const std::string& where,
                                       std::vector<std::string>& errors) {
    if (!entry.is_object() || !entry.contains("per_second") || !entry["per_second"].is_number_unsigned() ||
        entry["per_second"].get<std::uint64_t>() == 0 || !entry.contains("policy") || !entry["policy"].is_string()) {
        errors.push_back("s23_network/opcode_limits.json, " + where + ": needs per_second > 0 and policy");
        return std::nullopt;
    }
    OpcodeLimit limit;
    limit.per_second = entry["per_second"].get<std::uint32_t>();
    const auto policy = entry["policy"].get<std::string>();
    if (policy == "log") {
        limit.policy = LimitPolicy::log;
    } else if (policy == "drop") {
        limit.policy = LimitPolicy::drop;
    } else if (policy == "kick") {
        limit.policy = LimitPolicy::kick;
    } else {
        errors.push_back("s23_network/opcode_limits.json, " + where + ": policy must be log, drop or kick");
        return std::nullopt;
    }
    return limit;
}

}  // namespace

const char* limit_policy_name(LimitPolicy policy) {
    switch (policy) {
        case LimitPolicy::log: return "log";
        case LimitPolicy::drop: return "drop";
        case LimitPolicy::kick: return "kick";
    }
    return "unknown";
}

OpcodeLimits OpcodeLimits::parse(const nlohmann::json& data, std::vector<std::string>& errors) {
    OpcodeLimits limits;
    if (!data.is_object()) {
        errors.push_back("s23_network/opcode_limits.json: must be an object");
        return limits;
    }
    if (data.contains("default")) {
        if (auto limit = parse_limit(data["default"], "default", errors)) limits.default_ = *limit;
    }
    if (data.contains("opcodes")) {
        if (!data["opcodes"].is_object()) {
            errors.push_back("s23_network/opcode_limits.json: opcodes must be an object");
            return limits;
        }
        for (const auto& [name, entry] : data["opcodes"].items()) {
            const auto opcode = opcode_by_name(name);
            if (!opcode) {
                errors.push_back("s23_network/opcode_limits.json: unknown opcode " + name);
                continue;
            }
            if (auto limit = parse_limit(entry, name, errors)) {
                limits.per_opcode_[static_cast<std::uint16_t>(*opcode)] = *limit;
            }
        }
    }
    return limits;
}

const OpcodeLimit& OpcodeLimits::limit_for(Opcode opcode) const {
    auto it = per_opcode_.find(static_cast<std::uint16_t>(opcode));
    return it == per_opcode_.end() ? default_ : it->second;
}

std::uint32_t OpcodeCounter::count(Opcode opcode, std::uint64_t now_ms) {
    const std::uint64_t second = now_ms / 1000;
    if (second != second_) {
        second_ = second;
        counts_.clear();
    }
    return ++counts_[static_cast<std::uint16_t>(opcode)];
}

}  // namespace tf::network
