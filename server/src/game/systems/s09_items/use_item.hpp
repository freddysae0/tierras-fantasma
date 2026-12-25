// CMSG_USE_ITEM (docs/sistemas/09-objetos.md, "Usar un objeto"): checks the
// request, casts the spell of the item (06) and spends one use.
#pragma once

#include "common/opcodes.hpp"
#include "game/core/entity.hpp"

#include <cstdint>
#include <deque>
#include <unordered_map>

namespace tf {
class IItems;
class World;
class Session;
struct Packet;
}  // namespace tf

namespace tf::s09 {

class UseItem {
public:
    UseItem(World& world, IItems& items, std::uint32_t per_second) : world_(world), items_(items), per_second_(per_second) {}

    void handle(Session& session, Packet& packet);
    void forget_session(std::uint64_t session_id) { sessions_.erase(session_id); }

private:
    struct Request {
        std::uint32_t request_id = 0;
        std::uint8_t container = 0, slot = 0;
        std::uint64_t item_guid = 0;
        ObjectGuid target;
        bool confirm_bind = false;
    };
    struct Answer {
        std::uint32_t request_id = 0;
        UseItemResult result = UseItemResult::USE_ITEM_OK;
        std::uint8_t reason = 0;  // SpellFailReason, only with USE_ITEM_CAST_FAILED
    };
    struct SessionState {
        std::uint64_t window_start_ms = 0;
        std::uint32_t window_requests = 0;
        std::deque<Answer> answers;  // the last ones: a repeated request_id spends nothing
    };

    Answer use(Player& player, const Request& request);
    void send(Session& session, const Answer& answer);

    World& world_;
    IItems& items_;
    std::uint32_t per_second_;
    std::unordered_map<std::uint64_t, SessionState> sessions_;
};

}  // namespace tf::s09
