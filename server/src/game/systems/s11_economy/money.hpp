// Money of a character (IMoney): one u64 in cornados between 0 and kMaxMoney.
//
//   - Every change is all or nothing (R3, R4), publishes MoneyChanged, tells
//     the client (SMSG_MONEY_UPDATE) and queues a money_ledger row (R2).
//   - The money and the queued ledger rows are written together by the
//     CharacterPart, in the same transaction as the rest of the character.
//   - A trade window *reserves* money (R18): it cannot be spent elsewhere
//     while the window is open.
#pragma once

#include "game/core/character_store.hpp"
#include "game/core/contracts/s11_money.hpp"
#include "game/core/entity.hpp"

#include <cstdint>
#include <string_view>
#include <vector>

namespace tf {
class World;
}

namespace tf::s11 {

struct LedgerEntry {
    std::int64_t at = 0;  // unix seconds
    std::int64_t delta = 0;
    std::uint64_t balance_after = 0;
    MoneyReason reason = MoneyReason::other;
    std::uint64_t correlation_id = 0;
};

struct MoneyState : Component {
    std::uint64_t money = 0;
    std::uint64_t reserved = 0;  // offered in an open trade window
    // Rows not written yet. Mutable: the save snapshot (const Player&) takes them.
    mutable std::vector<LedgerEntry> pending_ledger;
};

std::string_view reason_name(MoneyReason reason);  // "VENDOR_BUY"... (money_ledger.reason)

class MoneyService final : public IMoney {
public:
    explicit MoneyService(World& world) : world_(world) {}

    std::uint64_t money(const Player& player) const override;
    bool modify_money(Player& player, std::int64_t delta, MoneyReason reason) override;

    // Same, with the id that links the ledger row to a trade, a mail...
    bool modify_money(Player& player, std::int64_t delta, MoneyReason reason, std::uint64_t correlation_id);
    // Money that can be spent: total minus what an open trade reserves.
    std::uint64_t available(const Player& player) const;
    // True if `amount` more would still fit under the cap.
    bool can_receive(const Player& player, std::uint64_t amount) const;
    bool reserve(Player& player, std::uint64_t amount);
    void release(Player& player, std::uint64_t amount);
    // How much there is. The change is 0 when it only tells it.
    void send_money(const Player& player, std::int64_t delta, MoneyReason reason);

    CharacterPart character_part() const;

private:
    World& world_;
};

}  // namespace tf::s11
