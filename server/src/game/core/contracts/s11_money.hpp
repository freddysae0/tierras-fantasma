// Contract of system 11 (docs/sistemas/11-moneda-vendedores-y-comercio.md). The owner system implements it and
// provides it in install(); others get it from world.services().get<IMoney>().
// Adding a method is fine (implement it in the owner, fake it in tests);
// changing or removing one breaks other systems: avoid it.
#pragma once

#include "game/core/entity.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace tf {

enum class MoneyReason : std::uint8_t { loot, vendor_buy, vendor_sell, repair, trade, mail, auction, quest, training, breach, gm, other,
                                       vendor_buyback  // added by 11 (keep the order: SMSG_MONEY_UPDATE sends it as u8)
};

class IMoney {
public:
    virtual ~IMoney() = default;
    virtual std::uint64_t money(const Player& player) const = 0;  // in copper
    // False (and no change) if it would go below 0 or above the cap. Publishes MoneyChanged.
    virtual bool modify_money(Player& player, std::int64_t delta, MoneyReason reason) = 0;
    // System mail with an item (item_id 0 = none) and/or money, e.g. loot that did not fit in the bags (12).
    // False if mail is not available: the caller keeps the reward. Default until 11 implements mail.
    virtual bool send_system_mail(ObjectGuid /*recipient*/, std::uint32_t /*item_id*/, std::uint32_t /*count*/,
                                  std::uint64_t /*money*/) {
        return false;
    }
};

}  // namespace tf
