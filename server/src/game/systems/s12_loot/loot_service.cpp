#include "game/systems/s12_loot/loot_service.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s07_death.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/core/contracts/s11_mail.hpp"
#include "game/core/contracts/s11_money.hpp"
#include "game/core/contracts/s16_quests.hpp"
#include "game/core/kill_credit.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <cmath>
#include <random>

namespace tf::loot {

namespace {

std::uint64_t mix(std::uint64_t a, std::uint64_t b) {
    Rng rng(a ^ (b * 0x9E3779B97F4A7C15ull));
    return rng.next();
}

std::int64_t db_int(std::uint64_t value) { return static_cast<std::int64_t>(value); }

}  // namespace

LootConfig config_from(const Config& config) {
    LootConfig c;
    c.open_range = static_cast<float>(config.get_int("Loot.OpenRangeTiles", 2));
    c.keep_range = static_cast<float>(config.get_int("Loot.KeepRangeTiles", 3));
    c.corpse_ms = static_cast<std::uint64_t>(config.get_int("Loot.CorpseSeconds", 300)) * 1000;
    c.free_for_all_ms = static_cast<std::uint64_t>(config.get_int("Loot.FreeForAllSeconds", 0)) * 1000;
    c.pending_retry_ms = static_cast<std::uint64_t>(config.get_int("Loot.PendingRetrySeconds", 5)) * 1000;
    c.roll_ms = static_cast<std::uint64_t>(config.get_int("Loot.RollSeconds", 60)) * 1000;
    c.realm_version = config.get_string("Loot.RealmGameVersion", "0.1");
    c.random_seed = static_cast<std::uint64_t>(config.get_int("Loot.RandomSeed", 0));
    return c;
}

bool CorpseLoot::empty() const {
    if (money > 0 && !money_taken) return false;
    return std::none_of(slots.begin(), slots.end(),
                        [](const LootSlot& s) { return s.state != LootSlotState::LOOT_SLOT_TAKEN; });
}

bool CorpseLoot::rolling() const {
    return std::any_of(slots.begin(), slots.end(), [](const LootSlot& s) { return s.state == LootSlotState::LOOT_SLOT_ROLLING; });
}

LootService::LootService(World& world, LootConfig config, LootTables tables)
    : world_(world), config_(std::move(config)), tables_(std::move(tables)), seed_base_(config_.random_seed) {
    if (seed_base_ == 0) seed_base_ = (static_cast<std::uint64_t>(std::random_device{}()) << 32) | std::random_device{}();
}

// ---------------------------------------------------------------- ILoot ---

std::vector<LootItem> LootService::roll(std::uint32_t loot_table_id, std::uint64_t seed) const {
    RollOptions options;
    options.realm_version = config_.realm_version;  // no player here: quest items never drop
    return tables_.roll(loot_table_id, seed, options);
}

bool LootService::is_lootable_by(ObjectGuid corpse, const Player& player) const {
    const CorpseLoot* loot = loot_of(corpse);
    return loot && !loot->empty() && can_open(*loot, player);
}

std::size_t LootService::pending_count(const Player& player) const {
    const auto* pending = player.get<PendingRewards>();
    if (!pending) return 0;
    return pending->items.size() + (pending->money > 0 ? 1 : 0);
}

bool LootService::holds_corpse(ObjectGuid corpse) const {
    const CorpseLoot* loot = loot_of(corpse);
    return loot && (loot->rolling() || (loot->was_rolled && world_.now_ms() < loot->expires_ms));
}

const CorpseLoot* LootService::loot_of(ObjectGuid corpse) const {
    auto it = loot_by_corpse_.find(corpse);
    if (it == loot_by_corpse_.end()) return nullptr;
    auto loot = loots_.find(it->second);
    return loot == loots_.end() ? nullptr : &loot->second;
}

CorpseLoot* LootService::find_loot(std::uint32_t loot_id) {
    auto it = loots_.find(loot_id);
    return it == loots_.end() ? nullptr : &it->second;
}

// ----------------------------------------------------------- generation ---

void LootService::on_creature_killed(const CreatureKilled& event) {
    if (event.tapped_by.empty()) {  // nobody earned it: nothing to loot
        world_.events().publish(LootCleared{event.creature, false});
        return;
    }
    const Creature* creature = world_.find_creature(event.creature);
    if (!creature) {
        // 08 must keep the corpse until LootCleared; without it there is nothing to open.
        metrics().increment("loot.corpse_missing");
        log::warn("loot.corpse_missing", {{"creature", event.creature.raw}, {"entry", event.entry}});
        return;
    }

    std::uint32_t table_id = 0;
    std::uint32_t money_min = 0, money_max = 0;
    if (auto* creatures = world_.services().get<ICreatures>()) {
        if (const CreatureInfo* info = creatures->info(event.entry)) {
            table_id = info->loot_id;
            money_min = info->money_min;
            money_max = info->money_max;
        }
    }
    const LootTable* table = tables_.find(table_id);
    if (money_max == 0 && table) {  // no coins in creature_template: the table's money per level
        money_min = table->money_per_level_min * event.level;
        money_max = table->money_per_level_max * event.level;
    }

    CorpseLoot loot;
    loot.loot_id = next_loot_id_++;
    loot.corpse = event.creature;
    loot.position = creature->position;
    loot.table_id = table_id;
    loot.seed = mix(seed_base_, event.creature.raw ^ (++generated_ << 40) ^ world_.now_ms());
    // The group that claimed it: the first to hit may have left it, or the game.
    loot.group = kill_owners(world_, event);
    const bool still_theirs = std::find(loot.group.begin(), loot.group.end(), event.tapped_by) != loot.group.end();
    loot.owner = still_theirs || loot.group.empty() ? event.tapped_by : loot.group.front();
    loot.created_ms = world_.now_ms();
    loot.expires_ms = loot.created_ms + config_.corpse_ms;

    const Player* owner = world_.find_player(loot.owner);
    for (std::size_t i = 0; !owner && i < loot.group.size(); ++i) owner = world_.find_player(loot.group[i]);
    if (owner) loot.owner_faction = owner->faction;

    RollOptions options;
    options.realm_version = config_.realm_version;
    auto* quests = world_.services().get<IQuests>();
    if (owner && quests) options.has_quest = [owner, quests](std::uint32_t quest) { return quests->has_quest(*owner, quest); };
    Rng rng(loot.seed);
    std::vector<LootItem> items;
    tables_.roll_into(table_id, rng, options, items);
    loot.money = money_max > 0 ? rng.between(money_min, money_max) : 0;

    const std::size_t room = kMaxLootEntries - (loot.money > 0 ? 1 : 0);  // R6
    if (items.size() > room) items.resize(room);
    for (const auto& item : items) loot.slots.push_back({item.item_id, item.count, LootSlotState::LOOT_SLOT_AVAILABLE, item.quest, false, {}});
    if (!loot.empty()) set_up_sharing(loot, event);

    log::info("loot.generated", {{"source", "CREATURE"},
                                 {"loot_id", loot.loot_id},
                                 {"table", table_id},
                                 {"target", event.creature.raw},
                                 {"seed", loot.seed},
                                 {"entries", loot.slots.size()},
                                 {"money", loot.money},
                                 {"mode", static_cast<int>(loot.method)},
                                 {"owner_guid", loot.owner.raw}});
    if (loot.slots.empty() && loot.money == 0) {
        world_.events().publish(LootCleared{event.creature, false});
        return;
    }
    metrics().increment("loot_money_created_total.creature", loot.money);
    metrics().increment("loot_items_created_total.creature", loot.slots.size());

    const auto id = loot.loot_id;
    loot_by_corpse_[loot.corpse] = id;
    auto& stored = loots_.emplace(id, std::move(loot)).first->second;
    sync_sparkles(stored);
}

// ------------------------------------------------------------- rights ---

bool LootService::has_rights(const CorpseLoot& loot, const Player& player) const {
    if (player.guid() == loot.owner) return true;
    if (std::find(loot.group.begin(), loot.group.end(), player.guid()) != loot.group.end()) return true;
    return config_.free_for_all_ms > 0 && world_.now_ms() >= loot.created_ms + config_.free_for_all_ms &&
           player.faction == loot.owner_faction;
}

bool LootService::is_dead(const Player& player) const {
    auto* death = world_.services().get<IDeath>();
    return death && death->is_dead(player);
}

float LootService::distance(const CorpseLoot& loot, const Player& player) const {
    if (loot.position.map_id != player.position.map_id) return 1e9f;
    return std::hypot(loot.position.x - player.position.x, loot.position.y - player.position.y);
}

// ------------------------------------------------------------- packets ---

void LootService::send_to_viewers(const CorpseLoot& loot, const Packet& packet) {
    for (ObjectGuid viewer : loot.viewers) {
        if (Player* p = world_.find_player(viewer)) world_.send_to(*p, packet);
    }
}

void LootService::sync_sparkles(CorpseLoot& loot) {
    std::vector<ObjectGuid> holders = loot.group;
    if (std::find(holders.begin(), holders.end(), loot.owner) == holders.end()) holders.push_back(loot.owner);
    for (ObjectGuid guid : holders) {
        Player* player = world_.find_player(guid);
        if (!player) continue;
        const bool lootable = !loot.empty() && can_open(loot, *player);
        if (lootable == loot.sparkling.contains(guid)) continue;
        if (lootable) loot.sparkling.insert(guid);
        else loot.sparkling.erase(guid);
        send_available(*player, loot, lootable);
    }
}

void LootService::send_available(const Player& player, const CorpseLoot& loot, bool lootable) {
    ByteBuffer b;
    b.write_u64(loot.corpse.raw);
    b.write_u8(lootable ? 1 : 0);
    world_.send_to(player, {Opcode::SMSG_LOOT_AVAILABLE, std::move(b)});
}

void LootService::send_response(Player& player, ObjectGuid target, LootResult result, const CorpseLoot* loot) {
    if (loot && std::any_of(loot->slots.begin(), loot->slots.end(), [&](const LootSlot& s) { return gives(*loot, s, player); })) {
        send_master_list(player, *loot);
    }
    ByteBuffer b;
    b.write_u64(target.raw);
    b.write_u32(loot ? loot->loot_id : 0);
    b.write_u8(static_cast<std::uint8_t>(result));
    b.write_u32(loot && !loot->money_taken ? static_cast<std::uint32_t>(loot->money) : 0);
    std::vector<std::uint8_t> visible;
    if (loot) {
        for (std::size_t i = 0; i < loot->slots.size(); ++i) {
            if (can_see(*loot, loot->slots[i], player)) visible.push_back(static_cast<std::uint8_t>(i));
        }
    }
    b.write_u8(static_cast<std::uint8_t>(visible.size()));
    for (std::uint8_t i : visible) {
        b.write_u8(i);
        b.write_u32(loot->slots[i].item_id);
        b.write_u32(loot->slots[i].count);
        b.write_u8(static_cast<std::uint8_t>(loot->slots[i].state));
    }
    world_.send_to(player, {Opcode::SMSG_LOOT_RESPONSE, std::move(b)});
}

void LootService::send_failed(Player& player, std::uint32_t request_id, std::uint32_t loot_id, std::uint8_t slot,
                              LootResult result) {
    ByteBuffer b;
    b.write_u32(request_id);
    b.write_u32(loot_id);
    b.write_u8(slot);
    b.write_u8(static_cast<std::uint8_t>(result));
    world_.send_to(player, {Opcode::SMSG_LOOT_ACTION_FAILED, std::move(b)});
}

// --------------------------------------------------------------- window ---

void LootService::handle_loot(Player& player, ObjectGuid target) {
    auto it = loot_by_corpse_.find(target);
    CorpseLoot* loot = it == loot_by_corpse_.end() ? nullptr : find_loot(it->second);
    LootResult result = LootResult::LOOT_OK;
    if (!loot) result = LootResult::LOOT_NOT_FOUND;
    else if (is_dead(player)) result = LootResult::LOOT_DEAD;
    else if (!can_open(*loot, player)) result = LootResult::LOOT_NO_RIGHTS;
    else if (distance(*loot, player) > config_.open_range) result = LootResult::LOOT_TOO_FAR;
    if (result != LootResult::LOOT_OK) {
        metrics().increment("loot.open_rejected");
        send_response(player, target, result, nullptr);
        return;
    }

    auto& window = player.get_or_add<LootWindow>();
    if (window.loot_id != 0 && window.loot_id != loot->loot_id) {  // one window at a time
        if (CorpseLoot* previous = find_loot(window.loot_id)) {
            close_window(player, *previous, true);
            after_change(*previous);
        }
    }
    window.loot_id = loot->loot_id;
    start_rolls(*loot);  // the others looking at it see the change; this one, right below
    loot->viewers.insert(player.guid());
    send_response(player, target, LootResult::LOOT_OK, loot);
}

LootResult LootService::check_window(Player& player, std::uint32_t loot_id, CorpseLoot*& out) {
    out = find_loot(loot_id);
    const auto* window = player.get<LootWindow>();
    if (!out || !window || window->loot_id != loot_id || !out->viewers.contains(player.guid())) return LootResult::LOOT_NOT_OPEN;
    if (is_dead(player)) return LootResult::LOOT_DEAD;
    if (distance(*out, player) > config_.keep_range) return LootResult::LOOT_TOO_FAR;
    return LootResult::LOOT_OK;
}

void LootService::close_window(Player& player, CorpseLoot& loot, bool notify) {
    loot.viewers.erase(player.guid());
    if (auto* window = player.get<LootWindow>(); window && window->loot_id == loot.loot_id) window->loot_id = 0;
    if (loot.turn == player.guid()) end_turn(loot);  // what it leaves is for anybody, like in WoW
    if (notify) {
        ByteBuffer b;
        b.write_u32(loot.loot_id);
        world_.send_to(player, {Opcode::SMSG_LOOT_RELEASE, std::move(b)});
    }
}

void LootService::handle_release(Player& player, std::uint32_t loot_id) {
    CorpseLoot* loot = find_loot(loot_id);
    if (!loot || !loot->viewers.contains(player.guid())) return;
    close_window(player, *loot, true);
    after_change(*loot);
}

// ---------------------------------------------------------------- taking ---

LootResult LootService::take_item(Player& player, CorpseLoot& loot, std::uint8_t slot_index) {
    if (slot_index >= loot.slots.size()) return LootResult::LOOT_FAILED;
    LootSlot& slot = loot.slots[slot_index];
    if (slot.state == LootSlotState::LOOT_SLOT_ROLLING) return LootResult::LOOT_ROLLING;
    if (slot.state == LootSlotState::LOOT_SLOT_TAKEN || slot.state == LootSlotState::LOOT_SLOT_TAKING) {
        metrics().increment("loot_take_conflict_total");
        return LootResult::LOOT_ALREADY_TAKEN;
    }
    if (!can_take(loot, slot, player)) return LootResult::LOOT_NO_RIGHTS;
    auto* inventory = world_.services().get<IInventory>();
    if (!inventory) return LootResult::LOOT_FAILED;

    const auto before = slot.state;
    slot.state = LootSlotState::LOOT_SLOT_TAKING;  // R12: nobody else can ask for it meanwhile
    const AddItemResult stored = inventory->add_item(player, slot.item_id, slot.count, false);
    if (!stored.ok) {
        slot.state = before;  // R13
        return LootResult::LOOT_INV_FULL;
    }
    world_.events().publish(ItemLooted{player.guid(), slot.item_id, slot.count, loot.corpse});
    item_gone(loot, slot_index, player.guid(), loot.shared() ? "GROUP" : "SOLO");
    return LootResult::LOOT_OK;
}

LootResult LootService::take_money(Player& player, CorpseLoot& loot) {
    if (loot.money == 0 || loot.money_taken) {
        metrics().increment("loot_take_conflict_total");
        return LootResult::LOOT_ALREADY_TAKEN;
    }
    if (const auto result = split_money(player, loot); result != LootResult::LOOT_OK) return result;
    loot.money_taken = true;
    ByteBuffer cleared;
    cleared.write_u32(loot.loot_id);
    send_to_viewers(loot, {Opcode::SMSG_LOOT_MONEY_CLEARED, std::move(cleared)});
    log::info("loot.money_taken", {{"loot_id", loot.loot_id}, {"amount", loot.money}, {"character_guid", player.guid().raw}});
    return LootResult::LOOT_OK;
}

void LootService::handle_take_item(Player& player, std::uint32_t request_id, std::uint32_t loot_id, std::uint8_t slot) {
    CorpseLoot* loot = nullptr;
    LootResult result = check_window(player, loot_id, loot);
    if (result == LootResult::LOOT_OK) result = take_item(player, *loot, slot);
    if (result != LootResult::LOOT_OK) {
        send_failed(player, request_id, loot_id, slot, result);
        return;
    }
    after_change(*loot);
}

void LootService::handle_take_money(Player& player, std::uint32_t request_id, std::uint32_t loot_id) {
    CorpseLoot* loot = nullptr;
    LootResult result = check_window(player, loot_id, loot);
    if (result == LootResult::LOOT_OK) result = take_money(player, *loot);
    if (result != LootResult::LOOT_OK) {
        send_failed(player, request_id, loot_id, kMoneySlot, result);
        return;
    }
    after_change(*loot);
}

void LootService::handle_take_all(Player& player, std::uint32_t loot_id) {
    CorpseLoot* loot = nullptr;
    const LootResult result = check_window(player, loot_id, loot);
    if (result != LootResult::LOOT_OK) {
        send_failed(player, 0, loot_id, kMoneySlot, result);
        return;
    }
    if (loot->money > 0 && !loot->money_taken) {
        if (auto failed = take_money(player, *loot); failed != LootResult::LOOT_OK) send_failed(player, 0, loot_id, kMoneySlot, failed);
    }
    for (std::size_t i = 0; i < loot->slots.size(); ++i) {
        if (!can_take(*loot, loot->slots[i], player)) continue;
        const auto slot = static_cast<std::uint8_t>(i);
        if (auto failed = take_item(player, *loot, slot); failed != LootResult::LOOT_OK) send_failed(player, 0, loot_id, slot, failed);
    }
    after_change(*loot);
}

// An empty corpse stops sparkling; once nobody looks at it, 08 may remove it.
void LootService::after_change(CorpseLoot& loot) {
    sync_sparkles(loot);
    if (loot.empty() && loot.viewers.empty()) finish(loot.loot_id, false);
}

void LootService::finish(std::uint32_t loot_id, bool expired) {
    auto it = loots_.find(loot_id);
    if (it == loots_.end()) return;
    CorpseLoot loot = std::move(it->second);
    loots_.erase(it);
    loot_by_corpse_.erase(loot.corpse);
    loot.turn = {};
    for (ObjectGuid viewer : std::set<ObjectGuid>(loot.viewers)) {
        if (Player* p = world_.find_player(viewer)) close_window(*p, loot, true);
    }
    for (ObjectGuid guid : loot.sparkling) {
        Player* player = world_.find_player(guid);
        if (!player) continue;
        ByteBuffer b;
        b.write_u64(loot.corpse.raw);
        b.write_u8(0);
        world_.send_to(*player, {Opcode::SMSG_LOOT_AVAILABLE, std::move(b)});
    }
    for (std::size_t i = 0; i < loot.slots.size(); ++i) {  // won, but neither its winner nor the mail were there
        if (loot.slots[i].state != LootSlotState::LOOT_SLOT_ASSIGNED) continue;
        deliver_prize(loot, static_cast<std::uint8_t>(i));
        if (loot.slots[i].state != LootSlotState::LOOT_SLOT_TAKEN) {
            log::error("loot.prize_lost", {{"loot_id", loot.loot_id}, {"entry", loot.slots[i].item_id}, {"character_guid", loot.slots[i].winner.raw}});
        }
    }
    if (expired) {
        metrics().increment("loot.expired");
        log::info("loot.expired", {{"loot_id", loot.loot_id}, {"target", loot.corpse.raw}});
    }
    if (!expired) {  // fully looted: 08 shortens the corpse's life (08 R22)
        if (auto* creatures = world_.services().get<ICreatures>()) creatures->corpse_looted(loot.corpse);
    }
    world_.events().publish(LootCleared{loot.corpse, expired});
}

// ----------------------------------------------------------------- ticks ---

void LootService::update() {
    update_sharing();
    const auto now = world_.now_ms();
    std::vector<std::uint32_t> expired;
    std::vector<std::uint32_t> changed;
    for (auto& [id, loot] : loots_) {
        if (now >= loot.expires_ms && !loot.rolling()) {  // R10
            expired.push_back(id);
            continue;
        }
        for (ObjectGuid viewer : std::set<ObjectGuid>(loot.viewers)) {
            Player* p = world_.find_player(viewer);
            if (!p) {
                loot.viewers.erase(viewer);  // logged out
                changed.push_back(id);
            } else if (distance(loot, *p) > config_.keep_range || is_dead(*p)) {
                close_window(*p, loot, true);
                changed.push_back(id);
            }
        }
    }
    for (auto id : expired) finish(id, true);
    for (auto id : changed) {
        if (CorpseLoot* loot = find_loot(id)) after_change(*loot);
    }

    world_.for_each_player([&](Player& player) {
        auto* pending = player.get<PendingRewards>();
        if (pending && !pending->empty() && now >= pending->next_try_ms) deliver_pending(player);
    });
}

void LootService::on_entered_world(Player& player) {
    if (auto* pending = player.get<PendingRewards>(); pending && !pending->empty()) deliver_pending(player);
    // Its client knows nothing: the corpses it may open and the rolls it has not answered.
    for (auto& [id, loot] : loots_) {
        if (loot.sparkling.erase(player.guid()) > 0 || has_rights(loot, player)) sync_sparkles(loot);
    }
    for (auto& [id, roll] : rolls_) {
        for (auto& who : roll.participants) {
            if (who.guid == player.guid() && !who.choice) send_start_roll(player, id, roll, who);
        }
    }
}

// ----------------------------------------------------------------- grant ---

std::uint32_t LootService::store_item(Player& player, std::uint32_t item_id, std::uint32_t count, ObjectGuid source) {
    std::uint32_t added = 0;
    if (auto* inventory = world_.services().get<IInventory>()) added = inventory->add_item(player, item_id, count, true).added;
    if (added > 0) world_.events().publish(ItemLooted{player.guid(), item_id, added, source});
    return count - std::min(added, count);
}

// System mail of 11 (12 attachments per letter); what cannot be mailed stays in `items`/`money`.
void LootService::mail_leftovers(Player& player, std::vector<LootItem>& items, std::uint64_t& money) {
    auto* mail = world_.services().get<IMail>();
    if (!mail || (items.empty() && money == 0)) return;
    std::vector<LootItem> unsent;
    std::size_t next = 0;
    do {
        SystemMail letter;
        letter.receiver = player.guid();
        letter.kind = MailKind::system;
        letter.subject = "mail.loot_overflow";
        letter.money = money;
        const std::size_t end = std::min(items.size(), next + kMaxMailAttachments);
        for (std::size_t i = next; i < end; ++i) letter.items.push_back({items[i].item_id, items[i].count});
        if (mail->send_system_mail(letter)) {
            money = 0;
            log::info("loot.mailed_overflow", {{"character_guid", player.guid().raw}, {"items", letter.items.size()}, {"money", letter.money}});
        } else {
            unsent.insert(unsent.end(), items.begin() + static_cast<std::ptrdiff_t>(next), items.begin() + static_cast<std::ptrdiff_t>(end));
        }
        next = end;
    } while (next < items.size());
    items = std::move(unsent);
}

void LootService::grant(Player& player, const std::vector<LootItem>& items, std::uint64_t money) {
    hand_over(player, items, money, {});
}

void LootService::hand_over(Player& player, const std::vector<LootItem>& items, std::uint64_t money, ObjectGuid source) {
    std::vector<LootItem> left_items;
    std::uint64_t left_money = 0;
    for (const auto& item : items) {
        if (item.item_id == 0 || item.count == 0) continue;
        if (const auto left = store_item(player, item.item_id, item.count, source); left > 0) left_items.push_back({item.item_id, left});
    }
    if (money > 0) {
        auto* wallet = world_.services().get<IMoney>();
        if (!wallet || !wallet->modify_money(player, static_cast<std::int64_t>(money), MoneyReason::loot)) left_money = money;
    }
    mail_leftovers(player, left_items, left_money);
    if (left_items.empty() && left_money == 0) return;

    auto& pending = player.get_or_add<PendingRewards>();  // no mail: our own box
    pending.items.insert(pending.items.end(), left_items.begin(), left_items.end());
    pending.money += left_money;
    pending.next_try_ms = world_.now_ms() + config_.pending_retry_ms;
    metrics().increment("loot.pending_stored");
    log::info("loot.grant_pending", {{"character_guid", player.guid().raw}, {"items", pending.items.size()}, {"money", pending.money}});
    ByteBuffer b;
    b.write_u32(static_cast<std::uint32_t>(pending.items.size()));
    b.write_u32(static_cast<std::uint32_t>(pending.money));
    world_.send_to(player, {Opcode::SMSG_LOOT_PENDING, std::move(b)});
}

void LootService::deliver_pending(Player& player) {
    auto& pending = player.get_or_add<PendingRewards>();
    std::vector<LootItem> still;
    for (const auto& item : pending.items) {
        if (const auto left = store_item(player, item.item_id, item.count, {}); left > 0) still.push_back({item.item_id, left});
    }
    pending.items = std::move(still);
    if (pending.money > 0) {
        auto* wallet = world_.services().get<IMoney>();
        if (wallet && wallet->modify_money(player, static_cast<std::int64_t>(pending.money), MoneyReason::loot)) pending.money = 0;
    }
    mail_leftovers(player, pending.items, pending.money);
    pending.next_try_ms = world_.now_ms() + config_.pending_retry_ms;
    if (pending.empty()) log::info("loot.pending_delivered", {{"character_guid", player.guid().raw}});
}

// ----------------------------------------------------------- persistence ---

CharacterPart LootService::character_part() {
    CharacterPart part;
    part.name = "s12_loot";
    part.load = [](db::Database& db, ObjectGuid guid) -> CharacterPart::Apply {
        auto rows = std::make_shared<PendingRewards>();
        auto q = db.prepare("SELECT item_id, count, money FROM character_loot_pending WHERE guid = ?1 ORDER BY rowid");
        q.bind(1, db_int(guid.counter()));
        while (q.step()) {
            const auto item = static_cast<std::uint32_t>(q.column_int(0));
            if (item != 0) rows->items.push_back({item, static_cast<std::uint32_t>(q.column_int(1))});
            rows->money += static_cast<std::uint64_t>(q.column_int(2));
        }
        return [rows](Player& player) {
            auto& pending = player.get_or_add<PendingRewards>();
            pending.items = rows->items;
            pending.money = rows->money;
            pending.next_try_ms = 0;
        };
    };
    part.snapshot = [](const Player& player) -> CharacterPart::Write {
        PendingRewards copy;
        if (const auto* pending = player.get<PendingRewards>()) {
            copy.items = pending->items;
            copy.money = pending->money;
        }
        const auto guid = db_int(player.guid().counter());
        return [copy, guid](db::Database& db) {
            db.prepare("DELETE FROM character_loot_pending WHERE guid = ?1").bind(1, guid).run();
            for (const auto& item : copy.items) {
                db.prepare("INSERT INTO character_loot_pending (guid, item_id, count, money) VALUES (?1, ?2, ?3, 0)")
                    .bind(1, guid)
                    .bind(2, item.item_id)
                    .bind(3, item.count)
                    .run();
            }
            if (copy.money > 0) {
                db.prepare("INSERT INTO character_loot_pending (guid, item_id, count, money) VALUES (?1, 0, 0, ?2)")
                    .bind(1, guid)
                    .bind(2, db_int(copy.money))
                    .run();
            }
        };
    };
    part.erase = [](db::Database& db, ObjectGuid guid) {
        db.prepare("DELETE FROM character_loot_pending WHERE guid = ?1").bind(1, db_int(guid.counter())).run();
    };
    return part;
}

}  // namespace tf::loot
