#include "game/systems/s11_economy/vendors.hpp"

#include "common/db/database.hpp"
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s06_spells.hpp"
#include "game/core/contracts/s09_items.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/core/contracts/s24_persistence.hpp"
#include "game/systems/s11_economy/money.hpp"
#include "game/systems/s11_economy/trade.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <limits>

namespace tf::s11 {

// ------------------------------------------------------------ catalog ---

const VendorItem* Vendor::find(std::uint32_t item_entry) const {
    for (const auto& item : items) {
        if (item.item_entry == item_entry) return &item;
    }
    return nullptr;
}

bool VendorCatalog::load(const nlohmann::json& data, std::string& error) {
    try {
        for (const auto& v : data.at("vendors")) {
            Vendor vendor;
            vendor.creature_entry = v.at("creature_entry").get<std::uint32_t>();
            for (const auto& i : v.at("items")) {
                VendorItem item;
                item.item_entry = i.at("item_entry").get<std::uint32_t>();
                item.max_count = i.value("max_count", 0u);
                item.restock_seconds = i.value("restock_seconds", 0u);
                if (i.contains("buy_price") && !i["buy_price"].is_null()) item.buy_price = i["buy_price"].get<std::uint32_t>();
                item.batch = i.value("batch", 1u);
                if (item.item_entry == 0 || item.batch == 0) {
                    error = "vendor " + std::to_string(vendor.creature_entry) + ": item_entry and batch must be > 0";
                    return false;
                }
                if (vendor.find(item.item_entry)) {
                    error = "vendor " + std::to_string(vendor.creature_entry) + ": item " + std::to_string(item.item_entry) + " repeated";
                    return false;
                }
                vendor.items.push_back(item);
            }
            if (!vendors_.emplace(vendor.creature_entry, std::move(vendor)).second) {
                error = "vendor " + std::to_string(v.at("creature_entry").get<std::uint32_t>()) + " repeated";
                return false;
            }
        }
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
    return true;
}

const Vendor* VendorCatalog::find(std::uint32_t creature_entry) const {
    auto it = vendors_.find(creature_entry);
    return it == vendors_.end() ? nullptr : &it->second;
}

// ------------------------------------------------------------ service ---

VendorService::VendorService(World& world, MoneyService& money, TradeService& trade, VendorCatalog catalog,
                             EconomySettings settings)
    : world_(world), money_(money), trade_(trade), catalog_(std::move(catalog)), settings_(settings) {}

void VendorService::register_handlers() {
    auto with_player = [this](auto fn) {
        return [this, fn](Session& session, Packet& packet) {
            if (Player* player = world_.player_of(session)) fn(*player, packet.payload);
        };
    };
    world_.opcodes().add(Opcode::CMSG_LIST_INVENTORY, SessionState::in_world, with_player([this](Player& p, ByteBuffer& b) {
        if (auto guid = b.read_u64()) handle_list(p, *guid);
    }));
    world_.opcodes().add(Opcode::CMSG_BUY_ITEM, SessionState::in_world, with_player([this](Player& p, ByteBuffer& b) {
        auto request = b.read_u32();
        auto vendor = b.read_u64();
        auto entry = b.read_u32();
        auto count = b.read_u32();
        auto expected = b.read_u64();
        if (request && vendor && entry && count && expected) handle_buy(p, *request, *vendor, *entry, *count, *expected);
    }));
    world_.opcodes().add(Opcode::CMSG_SELL_ITEM, SessionState::in_world, with_player([this](Player& p, ByteBuffer& b) {
        auto request = b.read_u32();
        auto vendor = b.read_u64();
        auto entry = b.read_u32();
        auto count = b.read_u32();
        if (request && vendor && entry && count) handle_sell(p, *request, *vendor, *entry, *count);
    }));
    world_.opcodes().add(Opcode::CMSG_BUYBACK_ITEM, SessionState::in_world, with_player([this](Player& p, ByteBuffer& b) {
        auto request = b.read_u32();
        auto vendor = b.read_u64();
        auto slot = b.read_u8();
        if (request && vendor && slot) handle_buyback(p, *request, *vendor, *slot);
    }));
    world_.opcodes().add(Opcode::CMSG_REPAIR_ITEM, SessionState::in_world, with_player([this](Player& p, ByteBuffer& b) {
        auto request = b.read_u32();
        auto vendor = b.read_u64();
        auto item = b.read_u64();
        if (request && vendor && item) handle_repair(p, *request, *vendor, *item);
    }));
}

void VendorService::load_stock() {
    auto& db = world_.characters_db().startup_connection();
    auto q = db.prepare("SELECT vendor_entry, item_entry, current_count, next_restock_at FROM vendor_stock");
    const std::int64_t now = db::unix_now();
    while (q.step()) {
        const auto vendor = static_cast<std::uint32_t>(q.column_int(0));
        const auto item = static_cast<std::uint32_t>(q.column_int(1));
        const std::int64_t restock_at = q.column_int(3);
        Stock stock{static_cast<std::uint32_t>(q.column_int(2)), 0};
        if (restock_at > 0) stock.restock_at_ms = world_.now_ms() + static_cast<std::uint64_t>(std::max<std::int64_t>(0, restock_at - now)) * 1000;
        stock_[{vendor, item}] = stock;
    }
}

void VendorService::on_player_leaving(Player& player) {
    auto* buyback = player.get<BuybackState>();
    if (!buyback) return;
    for (const auto& entry : buyback->slots) {  // R12: the items are destroyed
        log::info("vendor.buyback_destroyed", {{"character_guid", player.guid().raw}, {"item_entry", entry.item_entry}, {"count", entry.count}});
    }
    buyback->slots.clear();
}

bool VendorService::has_good_price(const Player& player) const {
    if (settings_.good_price_spell_id == 0) return false;
    auto* spells = world_.services().get<ISpells>();
    return spells && spells->has_aura(player, settings_.good_price_spell_id);
}

std::uint64_t VendorService::buy_price(const Player& player, const VendorItem& item) const {
    std::uint64_t price = 0;
    if (item.buy_price) {
        price = *item.buy_price;
    } else if (auto* items = world_.services().get<IItems>()) {
        if (const ItemInfo* info = items->info(item.item_entry)) price = std::uint64_t{info->buy_price} * item.batch;
    }
    if (has_good_price(player)) price -= price * settings_.good_price_percent / 100;  // discount rounded down
    return price;
}

std::uint64_t VendorService::sell_price(const Player& player, const ItemInfo& info) const {
    std::uint64_t price = info.sell_price;
    if (has_good_price(player)) price += price * settings_.good_price_percent / 100;  // bonus rounded down
    return price;
}

const Vendor* VendorService::vendor_at(const Player& player, std::uint64_t vendor_guid) {
    Creature* npc = usable_npc(world_, player, vendor_guid, NpcFlag::vendor, settings_.vendor_range, true);
    return npc ? catalog_.find(npc->entry) : nullptr;
}

VendorService::Stock* VendorService::stock_of(const Vendor& vendor, const VendorItem& item) {
    if (item.max_count == 0) return nullptr;
    auto [it, inserted] = stock_.try_emplace({vendor.creature_entry, item.item_entry}, Stock{item.max_count, 0});
    Stock& stock = it->second;
    if (stock.restock_at_ms != 0 && world_.now_ms() >= stock.restock_at_ms) {  // R13
        stock.current = item.max_count;
        stock.restock_at_ms = 0;
    }
    return &stock;
}

void VendorService::persist_stock(std::uint32_t vendor_entry, std::uint32_t item_entry, const Stock& stock) {
    const std::int64_t restock_at =
        stock.restock_at_ms == 0 ? 0 : db::unix_now() + static_cast<std::int64_t>((stock.restock_at_ms - world_.now_ms()) / 1000);
    const std::uint32_t current = stock.current;
    world_.characters_db().post([vendor_entry, item_entry, current, restock_at](db::Database& db) {
        db.prepare(
              "INSERT INTO vendor_stock (vendor_entry, item_entry, current_count, next_restock_at) VALUES (?1, ?2, ?3, ?4)"
              " ON CONFLICT(vendor_entry, item_entry) DO UPDATE SET current_count = excluded.current_count,"
              " next_restock_at = excluded.next_restock_at")
            .bind(1, vendor_entry)
            .bind(2, item_entry)
            .bind(3, current)
            .bind(4, restock_at)
            .run();
    });
}

// ----------------------------------------------------------- handlers ---

void VendorService::handle_list(Player& player, std::uint64_t vendor_guid) {
    trade_.cancel_for(player, TradeReason::TRADE_REASON_OPENED_VENDOR);  // R24
    const Vendor* vendor = vendor_at(player, vendor_guid);
    if (!vendor) {
        send_result(player, 0, VendorAction::VENDOR_ACTION_LIST, VendorResult::VENDOR_TOO_FAR);
        return;
    }
    Creature* npc = world_.find_creature(ObjectGuid{vendor_guid});
    auto* creatures = world_.services().get<ICreatures>();
    const bool can_repair = creatures && npc && creatures->has_npc_flag(*npc, NpcFlag::repair);

    ByteBuffer b;
    b.write_u64(vendor_guid);
    b.write_u8(can_repair ? 1 : 0);
    const std::size_t shown = std::min<std::size_t>(vendor->items.size(), 255);
    b.write_u8(static_cast<std::uint8_t>(shown));
    for (std::size_t i = 0; i < shown; ++i) {
        const VendorItem& item = vendor->items[i];
        const Stock* stock = stock_of(*vendor, item);
        b.write_u32(item.item_entry);
        b.write_u32(static_cast<std::uint32_t>(std::min<std::uint64_t>(buy_price(player, item), std::numeric_limits<std::uint32_t>::max())));
        b.write_i32(stock ? static_cast<std::int32_t>(stock->current) : -1);
        b.write_u32(item.batch);
    }
    world_.send_to(player, {Opcode::SMSG_LIST_INVENTORY, std::move(b)});
    send_buyback(player);
}

void VendorService::handle_buy(Player& player, std::uint32_t request_id, std::uint64_t vendor_guid, std::uint32_t item_entry,
                               std::uint32_t count, std::uint64_t expected_total) {
    constexpr auto action = VendorAction::VENDOR_ACTION_BUY;
    const Vendor* vendor = vendor_at(player, vendor_guid);
    if (!vendor) return send_result(player, request_id, action, VendorResult::VENDOR_TOO_FAR, item_entry, count);
    const VendorItem* item = vendor->find(item_entry);
    auto* inventory = world_.services().get<IInventory>();
    if (!item || !inventory) return send_result(player, request_id, action, VendorResult::VENDOR_NOT_SOLD_HERE, item_entry, count);
    if (count == 0 || count % item->batch != 0 || count / item->batch > 1000) {
        return send_result(player, request_id, action, VendorResult::VENDOR_BAD_COUNT, item_entry, count);
    }
    Stock* stock = stock_of(*vendor, *item);
    if (stock && stock->current < count) return send_result(player, request_id, action, VendorResult::VENDOR_OUT_OF_STOCK, item_entry, count);

    const std::uint64_t total = buy_price(player, *item) * (count / item->batch);
    if (expected_total != 0 && expected_total != total) {  // R5
        return send_result(player, request_id, action, VendorResult::VENDOR_PRICE_CHANGED, item_entry, count, total);
    }
    if (money_.available(player) < total) return send_result(player, request_id, action, VendorResult::VENDOR_NOT_ENOUGH_MONEY, item_entry, count, total);
    if (!inventory->can_store(player, item_entry, count)) return send_result(player, request_id, action, VendorResult::VENDOR_INV_FULL, item_entry, count);

    // R8: charge, create, take from the stock; undo the charge if the item does not fit after all.
    if (!money_.modify_money(player, -static_cast<std::int64_t>(total), MoneyReason::vendor_buy)) {
        return send_result(player, request_id, action, VendorResult::VENDOR_NOT_ENOUGH_MONEY, item_entry, count, total);
    }
    if (!inventory->add_item(player, item_entry, count).ok) {
        money_.modify_money(player, static_cast<std::int64_t>(total), MoneyReason::vendor_buy);
        return send_result(player, request_id, action, VendorResult::VENDOR_INV_FULL, item_entry, count);
    }
    if (stock) {
        stock->current -= count;
        if (stock->restock_at_ms == 0 && item->restock_seconds > 0) stock->restock_at_ms = world_.now_ms() + item->restock_seconds * 1000ull;
        persist_stock(vendor->creature_entry, item_entry, *stock);
    }
    metrics().increment("vendor_buy_total");
    log::info("vendor.buy", {{"character_guid", player.guid().raw}, {"vendor_entry", vendor->creature_entry},
                             {"item_entry", item_entry}, {"count", count}, {"price", total}});
    send_result(player, request_id, action, VendorResult::VENDOR_OK, item_entry, count, total);
    request_save(player);
}

void VendorService::handle_sell(Player& player, std::uint32_t request_id, std::uint64_t vendor_guid, std::uint32_t item_entry,
                                std::uint32_t count) {
    constexpr auto action = VendorAction::VENDOR_ACTION_SELL;
    const Vendor* vendor = vendor_at(player, vendor_guid);
    if (!vendor) return send_result(player, request_id, action, VendorResult::VENDOR_TOO_FAR, item_entry, count);
    auto* inventory = world_.services().get<IInventory>();
    auto* items = world_.services().get<IItems>();
    const ItemInfo* info = items ? items->info(item_entry) : nullptr;
    if (!inventory || !info) return send_result(player, request_id, action, VendorResult::VENDOR_ITEM_NOT_FOUND, item_entry, count);
    // R9: sell_price > 0, not a quest item, not flagged "no sell".
    if (info->sell_price == 0 || info->bonding == static_cast<std::uint8_t>(ItemBonding::quest) || (info->flags & item_flag_no_sell)) {
        return send_result(player, request_id, action, VendorResult::VENDOR_CANT_SELL, item_entry, count);
    }
    const std::uint32_t owned = inventory->count_item(player, item_entry);
    if (count == 0 || count > owned) return send_result(player, request_id, action, VendorResult::VENDOR_ITEM_NOT_FOUND, item_entry, count);
    if (count > owned - std::min(owned, trade_.locked_count(player, item_entry))) {  // case 13
        return send_result(player, request_id, action, VendorResult::VENDOR_ITEM_LOCKED, item_entry, count);
    }
    const std::uint64_t total = sell_price(player, *info) * count;
    if (!money_.can_receive(player, total)) return send_result(player, request_id, action, VendorResult::VENDOR_MONEY_CAP, item_entry, count, total);

    if (!inventory->remove_item(player, item_entry, count)) {
        return send_result(player, request_id, action, VendorResult::VENDOR_ITEM_NOT_FOUND, item_entry, count);
    }
    money_.modify_money(player, static_cast<std::int64_t>(total), MoneyReason::vendor_sell);

    // R10: newest buyback slot; with 12 full, the oldest is destroyed.
    auto& buyback = player.get_or_add<BuybackState>();
    buyback.slots.push_front({item_entry, count, total});
    if (buyback.slots.size() > kBuybackSlots) {
        const BuybackEntry oldest = buyback.slots.back();
        buyback.slots.pop_back();
        log::info("vendor.buyback_destroyed", {{"character_guid", player.guid().raw}, {"item_entry", oldest.item_entry}, {"count", oldest.count}});
    }
    metrics().increment("vendor_sell_total");
    log::info("vendor.sell", {{"character_guid", player.guid().raw}, {"vendor_entry", vendor->creature_entry},
                              {"item_entry", item_entry}, {"count", count}, {"price", total}});
    send_result(player, request_id, action, VendorResult::VENDOR_OK, item_entry, count, total);
    send_buyback(player);
    request_save(player);
}

void VendorService::handle_buyback(Player& player, std::uint32_t request_id, std::uint64_t vendor_guid, std::uint8_t slot) {
    constexpr auto action = VendorAction::VENDOR_ACTION_BUYBACK;
    if (!vendor_at(player, vendor_guid)) return send_result(player, request_id, action, VendorResult::VENDOR_TOO_FAR);
    auto& buyback = player.get_or_add<BuybackState>();
    auto* inventory = world_.services().get<IInventory>();
    if (slot >= buyback.slots.size() || !inventory) return send_result(player, request_id, action, VendorResult::VENDOR_BUYBACK_EMPTY);
    const BuybackEntry entry = buyback.slots[slot];
    if (money_.available(player) < entry.price) {
        return send_result(player, request_id, action, VendorResult::VENDOR_NOT_ENOUGH_MONEY, entry.item_entry, entry.count, entry.price);
    }
    if (!inventory->can_store(player, entry.item_entry, entry.count)) {
        return send_result(player, request_id, action, VendorResult::VENDOR_INV_FULL, entry.item_entry, entry.count);
    }
    if (!money_.modify_money(player, -static_cast<std::int64_t>(entry.price), MoneyReason::vendor_buyback)) {
        return send_result(player, request_id, action, VendorResult::VENDOR_NOT_ENOUGH_MONEY, entry.item_entry, entry.count, entry.price);
    }
    if (!inventory->add_item(player, entry.item_entry, entry.count).ok) {
        money_.modify_money(player, static_cast<std::int64_t>(entry.price), MoneyReason::vendor_buyback);
        return send_result(player, request_id, action, VendorResult::VENDOR_INV_FULL, entry.item_entry, entry.count);
    }
    buyback.slots.erase(buyback.slots.begin() + slot);
    send_result(player, request_id, action, VendorResult::VENDOR_OK, entry.item_entry, entry.count, entry.price);
    send_buyback(player);
    request_save(player);
}

void VendorService::handle_repair(Player& player, std::uint32_t request_id, std::uint64_t vendor_guid, std::uint64_t item_guid) {
    constexpr auto action = VendorAction::VENDOR_ACTION_REPAIR;
    // R14: only an NPC with the repair flag (asked to 08: without it, nobody repairs).
    if (!usable_npc(world_, player, vendor_guid, NpcFlag::repair, settings_.vendor_range, false)) {
        return send_result(player, request_id, action, VendorResult::VENDOR_NOT_A_VENDOR);
    }
    auto* items = world_.services().get<IItems>();
    const std::uint64_t cost = items ? items->repair_cost(player, item_guid) : 0;
    if (cost == 0) return send_result(player, request_id, action, VendorResult::VENDOR_NOTHING_TO_REPAIR);
    if (money_.available(player) < cost) return send_result(player, request_id, action, VendorResult::VENDOR_NOT_ENOUGH_MONEY, 0, 0, cost);
    // 09 computes the exact cost, charges it through IMoney and restores the durability (R22).
    const RepairResult result = items->repair(player, item_guid);
    if (!result.ok) return send_result(player, request_id, action, VendorResult::VENDOR_NOT_ENOUGH_MONEY, 0, 0, result.cost);
    send_result(player, request_id, action, VendorResult::VENDOR_OK, 0, 0, result.cost);
    request_save(player);
}

// -------------------------------------------------------------- utils ---

void VendorService::send_result(Player& player, std::uint32_t request_id, VendorAction action, VendorResult result,
                                std::uint32_t item_entry, std::uint32_t count, std::uint64_t money) {
    if (result != VendorResult::VENDOR_OK) metrics().increment("vendor_rejected_total");
    ByteBuffer b;
    b.write_u32(request_id);
    b.write_u8(static_cast<std::uint8_t>(action));
    b.write_u8(static_cast<std::uint8_t>(result));
    b.write_u32(item_entry);
    b.write_u32(count);
    b.write_u64(money);
    world_.send_to(player, {Opcode::SMSG_VENDOR_RESULT, std::move(b)});
}

void VendorService::send_buyback(Player& player) {
    const auto& slots = player.get_or_add<BuybackState>().slots;
    ByteBuffer b;
    b.write_u8(static_cast<std::uint8_t>(slots.size()));
    for (std::size_t i = 0; i < slots.size(); ++i) {
        b.write_u8(static_cast<std::uint8_t>(i));
        b.write_u32(slots[i].item_entry);
        b.write_u32(slots[i].count);
        b.write_u32(static_cast<std::uint32_t>(std::min<std::uint64_t>(slots[i].price, std::numeric_limits<std::uint32_t>::max())));
    }
    world_.send_to(player, {Opcode::SMSG_BUYBACK_LIST, std::move(b)});
}

void VendorService::request_save(const Player& player) {
    if (auto* persistence = world_.services().get<IPersistence>()) persistence->request_save(player);
}

}  // namespace tf::s11
