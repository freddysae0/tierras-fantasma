#include "game/systems/s11_economy/economy.hpp"

#include "game/world.hpp"

namespace tf::s11 {

EconomySettings EconomySettings::from(const Config& config) {
    EconomySettings s;
    s.vendor_range = static_cast<float>(config.get_int("Economy.VendorRange", 4));
    s.trade_range = static_cast<float>(config.get_int("Economy.TradeRange", 6));
    s.mailbox_range = static_cast<float>(config.get_int("Economy.MailboxRange", 3));
    s.trade_accept_lock_ms = static_cast<std::uint64_t>(config.get_int("Economy.TradeAcceptLockMs", 2000));
    s.trade_idle_timeout_ms = static_cast<std::uint64_t>(config.get_int("Economy.TradeIdleTimeoutSeconds", 300)) * 1000;
    s.trade_proposal_cooldown_ms = static_cast<std::uint64_t>(config.get_int("Economy.TradeProposalCooldownMs", 3000));
    s.good_price_spell_id = static_cast<std::uint32_t>(config.get_int("Economy.GoodPriceSpellId", 0));
    s.good_price_percent = static_cast<std::uint32_t>(config.get_int("Economy.GoodPricePercent", 10));
    s.mail_expire_seconds = config.get_int("Economy.MailExpireDays", 30) * 24 * 3600;
    return s;
}

Creature* usable_npc(World& world, const Player& player, std::uint64_t guid, NpcFlag flag, float range,
                     bool fallback_allowed) {
    Creature* npc = world.find_creature(ObjectGuid{guid});
    if (!npc || npc->position.map_id != player.position.map_id) return nullptr;
    if (centre_distance(player, *npc) > range) return nullptr;
    if (npc->faction != Faction::none && npc->faction != player.faction) return nullptr;
    if (auto* creatures = world.services().get<ICreatures>()) {
        return creatures->has_npc_flag(*npc, flag) ? npc : nullptr;
    }
    return fallback_allowed ? npc : nullptr;
}

}  // namespace tf::s11
