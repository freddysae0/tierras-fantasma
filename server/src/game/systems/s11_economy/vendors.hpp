// Vendors (R5-R14): what each NPC sells comes from data
// (server/data/s11_economy/vendors.json, like world.npc_vendor), keyed by the
// creature entry of 08. Buying, selling, the 12 buyback slots and repairing.
#pragma once

#include "game/core/entity.hpp"
#include "game/systems/s11_economy/economy.hpp"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <deque>
#include <map>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace tf {
class World;
struct ItemInfo;
}

namespace tf::s11 {

class MoneyService;
class TradeService;

struct VendorItem {
    std::uint32_t item_entry = 0;
    std::uint32_t max_count = 0;        // 0 = unlimited stock
    std::uint32_t restock_seconds = 0;  // full restock this long after the first sale
    std::optional<std::uint32_t> buy_price;  // price of one batch; nullopt = template buy_price x batch
    std::uint32_t batch = 1;
};

struct Vendor {
    std::uint32_t creature_entry = 0;
    std::vector<VendorItem> items;  // in slot order
    const VendorItem* find(std::uint32_t item_entry) const;
};

class VendorCatalog {
public:
    // {"vendors": [{"creature_entry": N, "items": [{"item_entry": N, "max_count": 0,
    //   "restock_seconds": 0, "buy_price": null, "batch": 1}]}]}
    bool load(const nlohmann::json& data, std::string& error);
    const Vendor* find(std::uint32_t creature_entry) const;
    std::size_t size() const { return vendors_.size(); }

private:
    std::unordered_map<std::uint32_t, Vendor> vendors_;
};

struct BuybackEntry {
    std::uint32_t item_entry = 0;
    std::uint32_t count = 0;
    std::uint64_t price = 0;  // exactly what the sale paid (R11)
};

// The 12 buyback slots, newest first. Only in memory: destroyed on logout (R12).
struct BuybackState : Component {
    std::deque<BuybackEntry> slots;
};

class VendorService {
public:
    VendorService(World& world, MoneyService& money, TradeService& trade, VendorCatalog catalog, EconomySettings settings);

    void register_handlers();
    void load_stock();  // vendor_stock rows (startup, before the loop)
    void on_player_leaving(Player& player);  // R12

    // Final prices for this player (the goblin "Buen precio" aura, decision C3).
    std::uint64_t buy_price(const Player& player, const VendorItem& item) const;
    std::uint64_t sell_price(const Player& player, const ItemInfo& info) const;

private:
    struct Stock {
        std::uint32_t current = 0;
        std::uint64_t restock_at_ms = 0;  // world clock; 0 = no restock pending
    };

    void handle_list(Player& player, std::uint64_t vendor_guid);
    void handle_buy(Player& player, std::uint32_t request_id, std::uint64_t vendor_guid, std::uint32_t item_entry,
                    std::uint32_t count, std::uint64_t expected_total);
    void handle_sell(Player& player, std::uint32_t request_id, std::uint64_t vendor_guid, std::uint32_t item_entry,
                     std::uint32_t count);
    void handle_buyback(Player& player, std::uint32_t request_id, std::uint64_t vendor_guid, std::uint8_t slot);
    void handle_repair(Player& player, std::uint32_t request_id, std::uint64_t vendor_guid, std::uint64_t item_guid);

    const Vendor* vendor_at(const Player& player, std::uint64_t vendor_guid);
    Stock* stock_of(const Vendor& vendor, const VendorItem& item);  // nullptr = unlimited
    void persist_stock(std::uint32_t vendor_entry, std::uint32_t item_entry, const Stock& stock);
    bool has_good_price(const Player& player) const;
    void send_result(Player& player, std::uint32_t request_id, VendorAction action, VendorResult result,
                     std::uint32_t item_entry = 0, std::uint32_t count = 0, std::uint64_t money = 0);
    void send_buyback(Player& player);
    void request_save(const Player& player);

    World& world_;
    MoneyService& money_;
    TradeService& trade_;
    VendorCatalog catalog_;
    EconomySettings settings_;
    std::map<std::pair<std::uint32_t, std::uint32_t>, Stock> stock_;  // (vendor entry, item entry)
};

}  // namespace tf::s11
