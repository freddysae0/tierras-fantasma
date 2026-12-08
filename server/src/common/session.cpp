#include "common/session.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"

namespace tf {

const char* session_state_name(SessionState state) {
    switch (state) {
        case SessionState::unauthenticated: return "unauthenticated";
        case SessionState::authenticated: return "authenticated";
        case SessionState::in_world: return "in_world";
    }
    return "unknown";
}

void OpcodeTable::add(Opcode opcode, SessionState required_state, OpcodeHandler handler) {
    entries_[static_cast<std::uint16_t>(opcode)] = Entry{required_state, std::move(handler)};
}

const OpcodeTable::Entry* OpcodeTable::find(Opcode opcode) const {
    const auto it = entries_.find(static_cast<std::uint16_t>(opcode));
    return it == entries_.end() ? nullptr : &it->second;
}

SessionUpdateResult Session::update(const OpcodeTable& table, std::size_t max_packets) {
    SessionUpdateResult result;
    while (!inbox_.empty() && result.processed + result.dropped_wrong_state + result.dropped_unknown < max_packets) {
        Packet packet = std::move(inbox_.front());
        inbox_.pop_front();
        const auto op_value = static_cast<std::uint16_t>(packet.opcode);

        const auto* entry = table.find(packet.opcode);
        if (!entry) {
            ++result.dropped_unknown;
            metrics().increment("session.packets_dropped");
            log::warn("session.packet_dropped", {{"session_id", id_},
                                                  {"opcode", op_value},
                                                  {"reason", "unknown_opcode"},
                                                  {"state", session_state_name(state_)}});
            continue;
        }
        if (state_ < entry->required_state) {
            ++result.dropped_wrong_state;
            metrics().increment("session.packets_dropped");
            log::warn("session.packet_dropped", {{"session_id", id_},
                                                  {"opcode", opcode_name(packet.opcode)},
                                                  {"reason", "wrong_state"},
                                                  {"state", session_state_name(state_)},
                                                  {"required_state", session_state_name(entry->required_state)}});
            continue;
        }
        entry->handler(*this, packet);
        ++result.processed;
        metrics().increment("session.packets_processed");
    }
    return result;
}

std::vector<Packet> Session::take_outbox() {
    std::vector<Packet> out;
    out.swap(outbox_);
    return out;
}

void handle_ping(Session& session, Packet& packet) {
    const auto sequence = packet.payload.read_u32().value_or(0);
    ByteBuffer reply;
    reply.write_u32(sequence);
    session.send(Packet{Opcode::SMSG_PONG, std::move(reply)});
}

}  // namespace tf
