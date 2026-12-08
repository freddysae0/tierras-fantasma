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

SessionUpdateResult Session::update(const OpcodeTable& table, std::size_t max_packets, PacketFilter* filter) {
    SessionUpdateResult result;
    auto handled = [&] {
        return result.processed + result.dropped_wrong_state + result.dropped_unknown + result.dropped_by_filter;
    };
    while (!inbox_.empty() && !close_requested_ && handled() < max_packets) {
        Packet packet = std::move(inbox_.front());
        inbox_.pop_front();
        inbox_bytes_ -= packet.payload.size() + kHeaderSize;
        const auto op_value = static_cast<std::uint16_t>(packet.opcode);

        if (filter && !filter->allow(*this, packet)) {
            ++result.dropped_by_filter;
            continue;
        }
        if (close_requested_) break;  // the filter closed the session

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

void Session::close(SessionCloseReason reason) {
    if (close_requested_) return;
    const char* name = session_close_reason_name(reason);
    ByteBuffer payload;
    payload.write_u8(static_cast<std::uint8_t>(reason));
    send(Packet{Opcode::SMSG_SESSION_CLOSED, std::move(payload)});
    request_close();
    metrics().increment(std::string("net.session_closed.") + name);
    log::info("net.session_closed", {{"session_id", id_}, {"reason", name}, {"state", session_state_name(state_)}});
}

const char* session_close_reason_name(SessionCloseReason reason) {
    switch (reason) {
        case SessionCloseReason::DUPLICATE_LOGIN: return "DUPLICATE_LOGIN";
        case SessionCloseReason::BANNED: return "BANNED";
        case SessionCloseReason::SUSPENDED: return "SUSPENDED";
        case SessionCloseReason::KICKED: return "KICKED";
        case SessionCloseReason::SERVER_SHUTDOWN: return "SERVER_SHUTDOWN";
        case SessionCloseReason::IDLE: return "IDLE";
        case SessionCloseReason::PROTOCOL_ERROR: return "PROTOCOL_ERROR";
    }
    return "UNKNOWN";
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
