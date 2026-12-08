// Trade between two players (R15-R25), as in WoW: a window with 6 slots and
// money on each side and a double confirmation.
//
//   CMSG_INITIATE_TRADE -> PROPOSED (both) -> CMSG_BEGIN_TRADE (target) -> OPEN
//   SET_TRADE_ITEM / CLEAR_TRADE_ITEM / SET_TRADE_MONEY -> revision + 1, both
//     acceptances cleared, accepting locked for 2 s (anti bait-and-switch)
//   CMSG_ACCEPT_TRADE(revision) x 2 -> validate everything again -> commit
//
// Commit (L3 of odd/tasks/sistema-11-economy.md): every check first; then
// the items and money move in memory with undo steps (any failure puts
// everything back and cancels); then both characters are written in ONE
// transaction together with the trade_log row.
#pragma once

#include "game/core/contracts/s11_trade.hpp"
#include "game/core/entity.hpp"
#include "game/systems/s11_economy/economy.hpp"

#include <array>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <unordered_map>
#include <vector>

namespace tf {
class World;
}

namespace tf::s11 {

class MoneyService;

struct TradeItem {
    std::uint32_t item_entry = 0;
    std::uint32_t count = 0;
};

struct TradeOffer {
    std::array<std::optional<TradeItem>, kTradeSlots> slots;
    std::uint64_t money = 0;
    bool accepted = false;
    std::uint32_t count_of(std::uint32_t item_entry) const;
};

struct TradeWindow {
    std::uint64_t id = 0;
    ObjectGuid initiator, target;
    bool open = false;               // false while only proposed
    std::uint32_t revision = 0;
    std::uint64_t accept_unlock_at_ms = 0;
    std::uint64_t last_change_ms = 0;
    std::uint64_t opened_at_ms = 0;
    TradeOffer initiator_offer, target_offer;

    TradeOffer& offer_of(ObjectGuid player) { return player == initiator ? initiator_offer : target_offer; }
    ObjectGuid other_of(ObjectGuid player) const { return player == initiator ? target : initiator; }
};

class TradeService final : public ITrade {
public:
    TradeService(World& world, MoneyService& money, EconomySettings settings);

    void register_handlers();
    void subscribe_events();
    void update();  // distance, death, combat and idle checks (R24)
    void load_next_id();  // after MAX(trade_id) of trade_log

    // ITrade
    bool is_trading(const Player& player) const override;
    std::uint32_t locked_count(const Player& player, std::uint32_t item_entry) const override;
    void cancel_trade(Player& player) override;

    void cancel_for(Player& player, TradeReason reason);
    const TradeWindow* window_of(const Player& player) const;

private:
    void handle_initiate(Player& player, std::uint64_t target_guid);
    void handle_begin(Player& player, std::uint64_t trade_id);
    void handle_set_item(Player& player, std::uint64_t trade_id, std::uint8_t slot, std::uint32_t item_entry, std::uint32_t count);
    void handle_clear_item(Player& player, std::uint64_t trade_id, std::uint8_t slot);
    void handle_set_money(Player& player, std::uint64_t trade_id, std::uint64_t amount);
    void handle_accept(Player& player, std::uint64_t trade_id, std::uint32_t revision);
    void handle_unaccept(Player& player, std::uint64_t trade_id);
    void handle_cancel(Player& player, std::uint64_t trade_id);

    TradeWindow* open_window(Player& player, std::uint64_t trade_id);  // nullptr unless open and the id matches
    TradeReason pair_problem(const Player& a, const Player& b) const;  // R15 / R24
    TradeReason item_problem(const Player& player, const TradeOffer& offer, std::uint32_t item_entry, std::uint32_t extra) const;
    void changed(TradeWindow& window);
    void try_commit(TradeWindow& window);
    TradeReason validate_commit(TradeWindow& window, Player& a, Player& b) const;
    bool move_everything(TradeWindow& window, Player& a, Player& b);
    void persist(const TradeWindow& window, const Player& a, const Player& b);
    void close(TradeWindow& window, TradeStatus status, TradeReason reason);
    void send_status(const Player& player, const TradeWindow& window, TradeStatus status, TradeReason reason);
    void send_status(Player& player, std::uint64_t trade_id, TradeStatus status, TradeReason reason, ObjectGuid other);
    void send_update(const TradeWindow& window);

    World& world_;
    MoneyService& money_;
    EconomySettings settings_;
    std::uint64_t next_id_ = 1;
    bool committing_ = false;
    std::map<std::uint64_t, TradeWindow> windows_;
    std::unordered_map<ObjectGuid, std::uint64_t, ObjectGuidHash> window_of_;
    std::unordered_map<ObjectGuid, std::uint64_t, ObjectGuidHash> last_proposal_ms_;
};

}  // namespace tf::s11
