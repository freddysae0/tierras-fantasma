#include "game/systems/s09_items/items_service.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/core/contracts/s11_money.hpp"
#include "game/core/contracts/s13_professions.hpp"
#include "game/world.hpp"

#include <algorithm>

namespace tf::s09 {

namespace {

constexpr std::uint8_t kEquipmentSlots = 17;  // 0-16, docs/sistemas/10-inventario-y-equipo.md
constexpr int kLocationInventory = 1;
constexpr int kLocationDeleted = 9;

const char* quality_name(ItemQuality quality) {
    static const char* names[] = {"poor", "common", "uncommon", "rare", "epic"};
    return names[static_cast<int>(quality)];
}

std::uint64_t ceil_div(std::uint64_t a, std::uint64_t b) { return (a + b - 1) / b; }

}  // namespace

const char* source_name(ItemSource source) {
    static const char* names[] = {"LOOT_CREATURE", "LOOT_GATHER",  "LOOT_BATTLE",     "VENDOR_BUY",    "VENDOR_SELL",
                                  "CRAFT_RESULT",  "CRAFT_REAGENT", "CRAFT_FAIL_LOSS", "TRADE",         "MAIL",
                                  "MAIL_EXPIRED",  "AUCTION",      "BATTLE_SUPPLY",   "DESTROY_BY_PLAYER", "QUEST",
                                  "USE",           "GM",           "STARTING_GEAR", "INVENTORY"};
    const auto index = static_cast<std::size_t>(source);
    return index < std::size(names) ? names[index] : "UNKNOWN";
}

ItemsService::ItemsService(World& world, ItemCatalog catalog, std::uint64_t guid_block_size)
    : world_(world), catalog_(std::move(catalog)), guids_(guid_block_size) {}

void ItemsService::reserve_first_block() {
    guids_.add_block(reserve_guid_block(world_.characters_db().startup_connection(), "item", guids_.block_size()));
    metrics().increment("guid_block_reserved_total");
}

// ------------------------------------------------------------ templates ---

const ItemInfo* ItemsService::info(std::uint32_t item_id) const { return catalog_.find(item_id); }

bool ItemsService::can_use(const Player& player, std::uint32_t item_id) const {
    const ItemInfo* item = info(item_id);
    if (!item) return false;
    if (player.level < item->required_level) return false;
    if (item->allowed_classes != 0 && player.class_id > 0 &&
        (item->allowed_classes & (1u << (player.class_id - 1))) == 0) {
        return false;
    }
    if (item->allowed_races != 0 && player.race_id > 0 && (item->allowed_races & (1u << (player.race_id - 1))) == 0) {
        return false;
    }
    if (!catalog_.has_proficiency(player.class_id, player.level, *item)) return false;
    if (item->required_profession != 0) {
        auto* professions = world_.services().get<IProfessions>();
        if (!professions || professions->skill(player, item->required_profession) < item->required_skill) return false;
    }
    return true;
}

// ------------------------------------------------------------ guids ---

std::uint64_t ItemsService::next_item_guid() {
    const std::uint64_t guid = guids_.take();
    if (guid == 0) log::error("item.guid_exhausted", {{"block_size", guids_.block_size()}});
    request_block_if_needed();
    return guid;
}

void ItemsService::request_block_if_needed() {
    if (!guids_.wants_block()) return;
    guids_.mark_requested();
    auto block = std::make_shared<GuidBlock>();
    const std::uint64_t size = guids_.block_size();
    world_.characters_db().post(
        [block, size](db::Database& db) { *block = reserve_guid_block(db, "item", size); },
        [this, block] {
            if (block->remaining() == 0) {  // the job failed: ask again next time
                guids_.add_block({});
                return;
            }
            guids_.add_block(*block);
            metrics().increment("guid_block_reserved_total");
        });
}

// ------------------------------------------------------------ instances ---

ItemInstance* ItemsService::find_mut(Player& player, std::uint64_t guid) {
    auto* store = player.get<ItemInstances>();
    if (!store) return nullptr;
    auto it = store->items.find(guid);
    return it == store->items.end() ? nullptr : &it->second;
}

const ItemInstance* ItemsService::instance(const Player& player, std::uint64_t guid) const {
    const auto* store = player.get<ItemInstances>();
    if (!store) return nullptr;
    auto it = store->items.find(guid);
    return it == store->items.end() ? nullptr : &it->second;
}

std::vector<const ItemInstance*> ItemsService::instances(const Player& player) const {
    std::vector<const ItemInstance*> out;
    if (const auto* store = player.get<ItemInstances>()) {
        for (const auto& [guid, item] : store->items) out.push_back(&item);
    }
    return out;
}

std::uint64_t ItemsService::create_instance(Player& player, std::uint32_t item_id, std::uint32_t count,
                                            ItemSource source, ObjectGuid creator) {
    const ItemInfo* item = info(item_id);
    if (!item || count < 1 || count > item->max_stack) return 0;
    const std::uint64_t guid = next_item_guid();
    if (guid == 0) return 0;
    return store_instance(player, guid, *item, count, source, creator) ? guid : 0;
}

bool ItemsService::adopt_instance(Player& player, std::uint64_t guid, std::uint32_t item_id, std::uint32_t count,
                                  ItemSource source) {
    const ItemInfo* item = info(item_id);
    if (!item || guid == 0 || count < 1 || count > std::max<std::uint32_t>(item->max_stack, 1)) return false;
    if (auto* owned = player.get<ItemInstances>(); owned && owned->items.contains(guid)) return true;
    return store_instance(player, guid, *item, count, source, {});
}

bool ItemsService::store_instance(Player& player, std::uint64_t guid, const ItemInfo& item_ref, std::uint32_t count,
                                  ItemSource source, ObjectGuid creator) {
    const ItemInfo* item = &item_ref;
    const std::uint32_t item_id = item->id;

    ItemInstance instance;
    instance.guid = guid;
    instance.entry = item_id;
    instance.count = count;
    instance.max_durability = item->max_durability;
    instance.durability = item->max_durability;
    instance.charges = item->charges;
    instance.creator = creator;
    instance.bound = item->bonding == static_cast<std::uint8_t>(ItemBonding::on_pickup) ||
                     item->bonding == static_cast<std::uint8_t>(ItemBonding::quest);  // R15
    player.get_or_add<ItemInstances>().items[guid] = instance;

    // Row + ledger in one transaction (R7).
    const std::uint64_t owner = player.guid().counter();
    const std::string reason = source_name(source);
    world_.characters_db().post([instance, owner, reason](db::Database& db) {
        db::Transaction tx(db);
        const auto now = db::unix_now();
        auto insert = db.prepare(
            "INSERT INTO item_instance (guid, entry, owner_guid, location, count, durability, bound, charges,"
            " creator_guid, created_source, created_at) VALUES (?1, ?2, ?3, 1, ?4, ?5, ?6, ?7, ?8, ?9, ?10)");
        insert.bind(1, static_cast<std::int64_t>(instance.guid))
            .bind(2, instance.entry)
            .bind(3, static_cast<std::int64_t>(owner))
            .bind(4, instance.count)
            .bind(5, instance.durability)
            .bind(6, instance.bound ? 1 : 0)
            .bind(7, static_cast<int>(instance.charges));
        if (instance.creator.empty()) insert.bind_null(8);
        else insert.bind(8, static_cast<std::int64_t>(instance.creator.counter()));
        insert.bind(9, reason).bind(10, now).run();
        db.prepare(
              "INSERT INTO item_ledger (at, item_guid, entry, count, character_guid, event, reason)"
              " VALUES (?1, ?2, ?3, ?4, ?5, 'CREATE', ?6)")
            .bind(1, now)
            .bind(2, static_cast<std::int64_t>(instance.guid))
            .bind(3, instance.entry)
            .bind(4, instance.count)
            .bind(5, static_cast<std::int64_t>(owner))
            .bind(6, reason)
            .run();
        tx.commit();
    });

    log::info("item.created", {{"guid", guid}, {"entry", item_id}, {"quality", quality_name(item->quality)},
                               {"count", count}, {"reason", reason}, {"character_guid", owner}});
    metrics().increment(std::string("items_created_total{reason=") + reason + ",quality=" + quality_name(item->quality) + "}");
    if (instance.bound) log::info("item.bound", {{"guid", guid}, {"entry", item_id}, {"bind_type", item->bonding}});
    send_instance_data(player, instance);
    return true;
}

bool ItemsService::destroy_instance(Player& player, std::uint64_t guid, ItemSource source) {
    auto* store = player.get<ItemInstances>();
    if (!store || !store->items.contains(guid)) return false;
    const ItemInstance instance = store->items[guid];
    store->items.erase(guid);

    const std::uint64_t owner = player.guid().counter();
    const std::string reason = source_name(source);
    world_.characters_db().post([instance, owner, reason](db::Database& db) {
        db::Transaction tx(db);
        db.prepare("UPDATE item_instance SET location = ?1, version = version + 1 WHERE guid = ?2")
            .bind(1, kLocationDeleted)
            .bind(2, static_cast<std::int64_t>(instance.guid))
            .run();
        db.prepare(
              "INSERT INTO item_ledger (at, item_guid, entry, count, character_guid, event, reason)"
              " VALUES (?1, ?2, ?3, ?4, ?5, 'DESTROY', ?6)")
            .bind(1, db::unix_now())
            .bind(2, static_cast<std::int64_t>(instance.guid))
            .bind(3, instance.entry)
            .bind(4, instance.count)
            .bind(5, static_cast<std::int64_t>(owner))
            .bind(6, reason)
            .run();
        tx.commit();
    });

    const ItemInfo* item = info(instance.entry);
    const char* quality = item ? quality_name(item->quality) : "unknown";
    log::info("item.destroyed", {{"guid", guid}, {"entry", instance.entry}, {"quality", quality},
                                 {"count", instance.count}, {"reason", reason}, {"character_guid", owner}});
    metrics().increment(std::string("items_destroyed_total{reason=") + reason + ",quality=" + quality + "}");
    return true;
}

bool ItemsService::set_instance_count(Player& player, std::uint64_t guid, std::uint32_t count) {
    ItemInstance* instance = find_mut(player, guid);
    const ItemInfo* item = instance ? info(instance->entry) : nullptr;
    if (!item || count < 1 || count > item->max_stack) return false;  // R10
    if (instance->count == count) return true;
    instance->count = count;
    persist_state(player, *instance);
    send_instance_data(player, *instance);
    return true;
}

bool ItemsService::bind(Player& player, std::uint64_t guid) {
    ItemInstance* instance = find_mut(player, guid);
    if (!instance) return false;
    if (instance->bound) return true;
    instance->bound = true;
    persist_state(player, *instance);
    const ItemInfo* item = info(instance->entry);
    log::info("item.bound", {{"guid", guid}, {"entry", instance->entry}, {"bind_type", item ? item->bonding : 0}});
    send_instance_data(player, *instance);
    return true;
}

bool ItemsService::use_charge(Player& player, std::uint64_t guid) {
    ItemInstance* instance = find_mut(player, guid);
    const ItemInfo* item = instance ? info(instance->entry) : nullptr;
    if (!instance) return false;
    if (instance->charges == 0 && item) instance->charges = item->charges;  // created before its template had charges
    if (instance->charges == 0) return false;
    if (item && item->bonding == static_cast<std::uint8_t>(ItemBonding::on_use)) instance->bound = true;
    if (--instance->charges > 0) {
        persist_state(player, *instance);
        send_instance_data(player, *instance);
        return true;
    }
    // Last use: a stack loses one item and recovers its charges; a single item is destroyed (R29).
    if (instance->count > 1) {
        instance->count -= 1;
        instance->charges = item ? item->charges : 1;
        // Not written here: 24 saves it with the bags, all at once. Written before
        // them, a crash in between would leave two different counts.
        send_instance_data(player, *instance);
        return true;
    }
    return destroy_instance(player, guid, ItemSource::use);
}

// Bridge between the stat model of 09 (idea.md: attack, defense, energy,
// health, crit, energy regen) and the WoW-style model of 03 (strength...
// spirit, ratings). Pending to unify: docs/sistemas/decisiones-pendientes.md C9.
UnitStatBonuses ItemsService::stat_bonuses(std::uint32_t item_id) const {
    UnitStatBonuses out;
    const ItemInfo* item = catalog_.find(item_id);
    if (!item) return out;
    out.armor = static_cast<std::int32_t>(item->armor);
    out.block_value = static_cast<std::int32_t>(item->block);
    out.weapon_speed_ms = item->weapon_speed_ms;
    out.shield = item->inventory_type == 16;
    auto primary = [&](Stat stat, std::int32_t v) { out.primary[static_cast<std::size_t>(stat)] += v; };
    for (const auto& line : item->stats) {
        const std::int32_t v = line.value;
        switch (static_cast<ItemStat>(line.type)) {
            case ItemStat::attack:
                out.attack_power += 2 * v;
                out.ranged_attack_power += 2 * v;
                out.spell_power += v;
                break;
            case ItemStat::defense: out.armor += 10 * v; break;
            case ItemStat::energy: primary(Stat::intellect, v); break;
            case ItemStat::health: primary(Stat::stamina, v); break;
            case ItemStat::crit:
                for (auto r : {CombatRating::crit_melee, CombatRating::crit_ranged, CombatRating::crit_spell}) {
                    out.ratings[static_cast<std::size_t>(r)] += v;
                }
                break;
            case ItemStat::energy_regen: primary(Stat::spirit, v); break;
            default: break;
        }
    }
    return out;
}

ItemBonuses ItemsService::bonuses(const Player& player, std::uint64_t guid) const {
    ItemBonuses out;
    const ItemInstance* instance = this->instance(player, guid);
    if (!instance || instance->broken() || !can_use(player, instance->entry)) return out;  // R13, R19
    const ItemInfo* item = info(instance->entry);
    for (const auto& stat : item->stats) {
        if (stat.type < std::size(out.stats)) out.stats[stat.type] += stat.value;
    }
    out.armor = item->armor;
    out.block = item->block;
    out.damage_min = item->damage_min;
    out.damage_max = item->damage_max;
    out.weapon_speed_ms = item->weapon_speed_ms;
    return out;
}

// ------------------------------------------------------------ durability ---

void ItemsService::apply_death_durability_loss(Player& player, ObjectGuid killer) {
    if (killer.type() == GuidType::player) return;  // R20: no loss in PvP deaths
    auto* inventory = world_.services().get<IInventory>();
    if (!inventory) return;
    std::vector<std::uint64_t> equipped;
    for (std::uint8_t slot = 0; slot < kEquipmentSlots; ++slot) {
        if (const auto guid = inventory->equipped_item_guid(player, slot)) equipped.push_back(guid);
    }
    lose_durability(player, equipped, catalog_.death_loss_pct());
}

void ItemsService::apply_spirit_healer_durability_loss(Player& player) {
    std::vector<std::uint64_t> all;
    for (const auto* item : instances(player)) all.push_back(item->guid);
    lose_durability(player, all, catalog_.spirit_healer_loss_pct());
}

void ItemsService::lose_durability(Player& player, const std::vector<std::uint64_t>& guids, std::uint32_t pct) {
    std::vector<const ItemInstance*> changed;
    bool broke = false;
    for (const auto guid : guids) {
        ItemInstance* instance = find_mut(player, guid);
        if (!instance || instance->max_durability == 0 || instance->durability == 0) continue;
        const std::uint32_t loss = static_cast<std::uint32_t>(ceil_div(std::uint64_t{instance->max_durability} * pct, 100));
        instance->durability = instance->durability > loss ? instance->durability - loss : 0;
        if (instance->durability == 0) {
            broke = true;
            log::info("item.broken", {{"guid", guid}, {"entry", instance->entry}});
            metrics().increment("durability_broken_total");
        }
        persist_state(player, *instance);
        changed.push_back(instance);
    }
    send_durability(player, changed);
    if (broke) recalculate_stats(player);  // R19: same tick
}

std::uint64_t ItemsService::cost_of(const ItemInstance& item) const {
    const ItemInfo* info = this->info(item.entry);
    if (!info || item.durability >= item.max_durability) return 0;
    const std::uint64_t points = item.max_durability - item.durability;
    return ceil_div(points * catalog_.repair_cost_per_point(info->quality, info->item_level) *
                        catalog_.repair_slot_factor(info->inventory_type),
                    1000);
}

std::uint64_t ItemsService::repair_cost(const Player& player, std::uint64_t guid) const {
    if (guid != 0) {
        const ItemInstance* item = instance(player, guid);
        return item ? cost_of(*item) : 0;
    }
    std::uint64_t total = 0;
    for (const auto* item : instances(player)) total += cost_of(*item);
    return total;
}

RepairResult ItemsService::repair(Player& player, std::uint64_t guid) {
    if (guid != 0 && !instance(player, guid)) return {};
    const std::uint64_t cost = repair_cost(player, guid);
    if (cost > 0) {
        auto* money = world_.services().get<IMoney>();
        if (!money || !money->modify_money(player, -static_cast<std::int64_t>(cost), MoneyReason::repair)) {
            return {false, cost};  // R22: nothing changes
        }
    }
    std::vector<const ItemInstance*> changed;
    bool was_broken = false;
    for (const auto* item : instances(player)) {
        if (guid != 0 && item->guid != guid) continue;
        if (item->durability >= item->max_durability) continue;
        ItemInstance* mut = find_mut(player, item->guid);
        was_broken = was_broken || mut->broken();
        log::info("item.repaired", {{"guid", mut->guid}, {"cost", cost_of(*mut)}});
        mut->durability = mut->max_durability;
        persist_state(player, *mut);
        changed.push_back(mut);
    }
    if (cost > 0) metrics().increment("repair_spent_total", cost);
    send_durability(player, changed);
    if (was_broken) recalculate_stats(player);
    return {true, cost};
}

// ------------------------------------------------------------ helpers ---

void ItemsService::persist_state(const Player& player, const ItemInstance& item) {
    const std::uint64_t owner = player.guid().counter();
    const ItemInstance copy = item;
    world_.characters_db().post([copy, owner](db::Database& db) {
        db.prepare(
              "UPDATE item_instance SET count = ?1, durability = ?2, bound = ?3, charges = ?4, version = version + 1"
              " WHERE guid = ?5 AND owner_guid = ?6")
            .bind(1, copy.count)
            .bind(2, copy.durability)
            .bind(3, copy.bound ? 1 : 0)
            .bind(4, static_cast<int>(copy.charges))
            .bind(5, static_cast<std::int64_t>(copy.guid))
            .bind(6, static_cast<std::int64_t>(owner))
            .run();
    });
}

void ItemsService::recalculate_stats(Player& player) {
    if (auto* stats = world_.services().get<IUnitStats>()) stats->recalculate(player);
}

void ItemsService::send_instance_data(const Player& player, const ItemInstance& item) {
    ByteBuffer b;
    b.write_u64(item.guid);
    b.write_u32(item.entry);
    b.write_u32(item.count);
    b.write_u32(item.durability);
    b.write_u32(item.max_durability);
    b.write_u8(item.bound ? 1 : 0);
    b.write_u16(item.charges);
    b.write_u64(item.creator.empty() ? 0 : item.creator.counter());
    world_.send_to(player, {Opcode::SMSG_ITEM_INSTANCE_DATA, std::move(b)});
}

void ItemsService::send_all_instance_data(const Player& player) {
    for (const auto* item : instances(player)) send_instance_data(player, *item);
}

void ItemsService::send_durability(const Player& player, const std::vector<const ItemInstance*>& items) {
    // The array count is a u8: split in packets of 255.
    for (std::size_t start = 0; start < items.size(); start += 255) {
        const std::size_t n = std::min<std::size_t>(255, items.size() - start);
        ByteBuffer b;
        b.write_u8(static_cast<std::uint8_t>(n));
        for (std::size_t i = start; i < start + n; ++i) {
            b.write_u64(items[i]->guid);
            b.write_u32(items[i]->durability);
            b.write_u32(items[i]->max_durability);
        }
        world_.send_to(player, {Opcode::SMSG_DURABILITY_UPDATE, std::move(b)});
    }
}

void ItemsService::write_query_response(std::uint32_t entry, Session& session) const {
    static const ItemInfo kEmpty{};
    const ItemInfo* found = info(entry);
    const ItemInfo& item = found ? *found : kEmpty;
    ByteBuffer b;
    b.write_u32(entry);
    b.write_u8(found ? 1 : 0);
    b.write_string(item.name);
    b.write_string(item.description);
    b.write_u8(static_cast<std::uint8_t>(item.quality));
    b.write_u8(item.item_class);
    b.write_u8(item.item_subclass);
    b.write_u8(item.inventory_type);
    b.write_u16(item.item_level);
    b.write_u8(item.required_level);
    b.write_u32(item.allowed_classes);
    b.write_u32(item.allowed_races);
    b.write_u8(item.bonding);
    b.write_u32(item.max_stack);
    b.write_u16(item.max_count);
    b.write_u8(item.unique_equipped ? 1 : 0);
    b.write_u8(item.bag_slots);
    b.write_u32(item.buy_price);
    b.write_u32(item.sell_price);
    b.write_u32(item.armor);
    b.write_u32(item.block);
    b.write_u32(item.damage_min);
    b.write_u32(item.damage_max);
    b.write_u32(item.weapon_speed_ms);
    b.write_u32(item.max_durability);
    b.write_u8(static_cast<std::uint8_t>(item.stats.size()));
    for (const auto& stat : item.stats) {
        b.write_u8(stat.type);
        b.write_i32(stat.value);
    }
    b.write_string(item.icon_key);
    b.write_u32(item.display_id);
    b.write_u32(item.flags);
    session.send({Opcode::SMSG_ITEM_QUERY_RESPONSE, std::move(b)});
}

}  // namespace tf::s09
