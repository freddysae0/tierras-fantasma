// System 11 · Moneda, vendedores y comercio (docs/sistemas/11-moneda-vendedores-y-comercio.md).
// Settings and small helpers shared by money, vendors, trade and mail.
#pragma once

#include "common/config.hpp"
#include "common/packet.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/entity.hpp"

#include <cmath>
#include <cstdint>

namespace tf {
class World;
}

namespace tf::s11 {

// R1: 999.999 doblas, 99 reales and 99 cornados (1 dobla = 100 reales = 10.000 cornados).
constexpr std::uint64_t kCornadosPerReal = 100;
constexpr std::uint64_t kCornadosPerDobla = 100 * kCornadosPerReal;
constexpr std::uint64_t kMaxMoney = 9'999'999'999ull;

constexpr std::size_t kBuybackSlots = 12;  // R10
constexpr std::size_t kTradeSlots = 6;     // the 7th ("will not be traded") is v0.3

// Economy.* keys of config/worldserver.d/s11_economy.conf.dist.
struct EconomySettings {
    float vendor_range = 4.0f;    // tiles (R6)
    float trade_range = 6.0f;     // tiles (R15, R24)
    float mailbox_range = 3.0f;   // tiles (R27)
    std::uint64_t trade_accept_lock_ms = 2000;       // R19
    std::uint64_t trade_idle_timeout_ms = 300'000;   // R24: 5 minutes without changes
    std::uint64_t trade_proposal_cooldown_ms = 3000; // one proposal every 3 seconds
    std::uint32_t good_price_spell_id = 0;  // goblin "Buen precio" aura (06); 0 = disabled (decision C3)
    std::uint32_t good_price_percent = 10;
    std::int64_t mail_expire_seconds = 30ll * 24 * 3600;

    static EconomySettings from(const Config& config);
};

// Euclidean distance between server positions, in tiles ("Distancias" of the spec).
inline float centre_distance(const Entity& a, const Entity& b) {
    return std::hypot(a.position.x - b.position.x, a.position.y - b.position.y);
}

// The NPC `guid` if the player can use it as `flag`: it exists, same map,
// within `range` tiles, neutral or of the player's faction, and has the flag
// (asked to 08; without 08 only `fallback_allowed` decides).
Creature* usable_npc(World& world, const Player& player, std::uint64_t guid, NpcFlag flag, float range,
                     bool fallback_allowed);

}  // namespace tf::s11
