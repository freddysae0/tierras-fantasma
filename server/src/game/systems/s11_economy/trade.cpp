#include "game/systems/s11_economy/trade.hpp"

#include "common/db/database.hpp"
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s07_death.hpp"
#include "game/core/contracts/s09_items.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/core/contracts/s15_social.hpp"
#include "game/core/contracts/s24_persistence.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s11_economy/money.hpp"
#include "game/world.hpp"

#include <nlohmann/json.hpp>

#include <map>
#include <memory>

namespace tf::s11 {

namespace {

std::map<std::uint32_t, std::uint32_t> totals(const TradeOffer& offer) {
    std::map<std::uint32_t, std::uint32_t> out;
    for (const auto& slot : offer.slots) {
        if (slot) out[slot->item_entry] += slot->count;
    }
    return out;
}

std::string items_json(const TradeOffer& offer) {
    nlohmann::json list = nlohmann::json::array();
    for (const auto& [entry, count] : totals(offer)) list.push_back({entry, count});
    return list.dump();
}

void write_offer(ByteBuffer& b, const TradeOffer& offer) {
    b.write_u64(offer.money);
    b.write_u8(offer.accepted ? 1 : 0);
    std::uint8_t used = 0;
    for (const auto& slot : offer.slots) used += slot ? 1 : 0;
    b.write_u8(used);
    for (std::size_t i = 0; i < offer.slots.size(); ++i) {
        if (!offer.slots[i]) continue;
        b.write_u8(static_cast<std::uint8_t>(i));
        b.write_u32(offer.slots[i]->item_entry);
        b.write_u32(offer.slots[i]->count);
    }
}

}  // namespace

std::uint32_t TradeOffer::count_of(std::uint32_t item_entry) const {
    std::uint32_t total = 0;
    for (const auto& slot : slots) {
        if (slot && slot->item_entry == item_entry) total += slot->count;
    }
    return total;
}

TradeService::TradeService(World& world, MoneyService& money, EconomySettings settings)
    : world_(world), money_(money), settings_(settings) {}

void TradeService::load_next_id() {
    auto q = world_.characters_db().startup_connection().prepare("SELECT COALESCE(MAX(trade_id), 0) FROM trade_log");
    if (q.step()) next_id_ = static_cast<std::uint64_t>(q.column_int(0)) + 1;
}

// ------------------------------------------------------------- wiring ---

void TradeService::register_handlers() {
    auto with_player = [this](auto fn) {
        return [this, fn](Session& session, Packet& packet) {
            if (Player* player = world_.player_of(session)) fn(*player, packet.payload);
        };
    };
    auto& ops = world_.opcodes();
    ops.add(Opcode::CMSG_INITIATE_TRADE, SessionState::in_world, with_player([this](Player& p, ByteBuffer& b) {
        if (auto target = b.read_u64()) handle_initiate(p, *target);
    }));
    ops.add(Opcode::CMSG_BEGIN_TRADE, SessionState::in_world, with_player([this](Player& p, ByteBuffer& b) {
        if (auto id = b.read_u64()) handle_begin(p, *id);
    }));
    ops.add(Opcode::CMSG_SET_TRADE_ITEM, SessionState::in_world, with_player([this](Player& p, ByteBuffer& b) {
        auto id = b.read_u64();
        auto slot = b.read_u8();
        auto entry = b.read_u32();
        auto count = b.read_u32();
        if (id && slot && entry && count) handle_set_item(p, *id, *slot, *entry, *count);
    }));
    ops.add(Opcode::CMSG_CLEAR_TRADE_ITEM, SessionState::in_world, with_player([this](Player& p, ByteBuffer& b) {
        auto id = b.read_u64();
        auto slot = b.read_u8();
        if (id && slot) handle_clear_item(p, *id, *slot);
    }));
    ops.add(Opcode::CMSG_SET_TRADE_MONEY, SessionState::in_world, with_player([this](Player& p, ByteBuffer& b) {
        auto id = b.read_u64();
        auto amount = b.read_u64();
        if (id && amount) handle_set_money(p, *id, *amount);
    }));
    ops.add(Opcode::CMSG_ACCEPT_TRADE, SessionState::in_world, with_player([this](Player& p, ByteBuffer& b) {
        auto id = b.read_u64();
        auto revision = b.read_u32();
        if (id && revision) handle_accept(p, *id, *revision);
    }));
    ops.add(Opcode::CMSG_UNACCEPT_TRADE, SessionState::in_world, with_player([this](Player& p, ByteBuffer& b) {
        if (auto id = b.read_u64()) handle_unaccept(p, *id);
    }));
    ops.add(Opcode::CMSG_CANCEL_TRADE, SessionState::in_world, with_player([this](Player& p, ByteBuffer& b) {
        if (auto id = b.read_u64()) handle_cancel(p, *id);
    }));
}

void TradeService::subscribe_events() {
    auto& events = world_.events();
    auto cancel_guid = [this](ObjectGuid guid, TradeReason reason) {
        auto it = window_of_.find(guid);
        if (it == window_of_.end()) return;
        auto window = windows_.find(it->second);
        if (window != windows_.end()) close(window->second, TradeStatus::TRADE_CANCELLED, reason);
    };
    events.subscribe<PlayerLeavingWorld>([cancel_guid](const PlayerLeavingWorld& e) { cancel_guid(e.player, TradeReason::TRADE_REASON_LOGGED_OUT); });
    events.subscribe<SessionClosed>([cancel_guid](const SessionClosed& e) {
        if (!e.player.empty()) cancel_guid(e.player, TradeReason::TRADE_REASON_LOGGED_OUT);
    });
    events.subscribe<PlayerDied>([cancel_guid](const PlayerDied& e) { cancel_guid(e.player, TradeReason::TRADE_REASON_DEAD); });
    events.subscribe<EnteredCombat>([cancel_guid](const EnteredCombat& e) { cancel_guid(e.entity, TradeReason::TRADE_REASON_IN_COMBAT); });
    // "Se cancela si alguien cambia algo": an offered item left the bags some other way.
    events.subscribe<ItemRemoved>([this, cancel_guid](const ItemRemoved& e) {
        if (committing_) return;
        const Player* player = world_.find_player(e.player);
        const TradeWindow* window = player ? window_of(*player) : nullptr;
        auto* inventory = world_.services().get<IInventory>();
        if (!window || !inventory) return;
        const auto& offer = e.player == window->initiator ? window->initiator_offer : window->target_offer;
        if (offer.count_of(e.item_id) > inventory->count_item(*player, e.item_id)) {
            cancel_guid(e.player, TradeReason::TRADE_REASON_INVENTORY_CHANGED);
        }
    });
}

void TradeService::update() {
    std::vector<std::uint64_t> ids;
    for (const auto& [id, window] : windows_) ids.push_back(id);
    for (std::uint64_t id : ids) {
        auto it = windows_.find(id);
        if (it == windows_.end()) continue;
        TradeWindow& window = it->second;
        Player* a = world_.find_player(window.initiator);
        Player* b = world_.find_player(window.target);
        if (!a || !b) {
            close(window, TradeStatus::TRADE_CANCELLED, TradeReason::TRADE_REASON_LOGGED_OUT);
        } else if (TradeReason problem = pair_problem(*a, *b); problem != TradeReason::TRADE_REASON_NONE) {
            close(window, TradeStatus::TRADE_CANCELLED, problem);
        } else if (world_.now_ms() - window.last_change_ms > settings_.trade_idle_timeout_ms) {
            close(window, TradeStatus::TRADE_CANCELLED, TradeReason::TRADE_REASON_TIMEOUT);
        }
    }
}

// ---------------------------------------------------------------- ITrade ---

bool TradeService::is_trading(const Player& player) const { return window_of_.count(player.guid()) != 0; }

const TradeWindow* TradeService::window_of(const Player& player) const {
    auto it = window_of_.find(player.guid());
    if (it == window_of_.end()) return nullptr;
    auto window = windows_.find(it->second);
    return window == windows_.end() ? nullptr : &window->second;
}

std::uint32_t TradeService::locked_count(const Player& player, std::uint32_t item_entry) const {
    const TradeWindow* window = window_of(player);
    if (!window) return 0;
    const auto& offer = player.guid() == window->initiator ? window->initiator_offer : window->target_offer;
    return offer.count_of(item_entry);
}

void TradeService::cancel_trade(Player& player) { cancel_for(player, TradeReason::TRADE_REASON_CANCELLED); }

void TradeService::cancel_for(Player& player, TradeReason reason) {
    auto it = window_of_.find(player.guid());
    if (it == window_of_.end()) return;
    auto window = windows_.find(it->second);
    if (window != windows_.end()) close(window->second, TradeStatus::TRADE_CANCELLED, reason);
}

// ----------------------------------------------------------- handlers ---

void TradeService::handle_initiate(Player& player, std::uint64_t target_guid) {
    auto reject = [&](TradeReason reason) { send_status(player, 0, TradeStatus::TRADE_CANCELLED, reason, ObjectGuid{target_guid}); };
    Player* target = world_.find_player(ObjectGuid{target_guid});
    if (!target) return reject(TradeReason::TRADE_REASON_TARGET_NOT_FOUND);
    if (target == &player) return reject(TradeReason::TRADE_REASON_SELF);
    const std::uint64_t now = world_.now_ms();
    auto last = last_proposal_ms_.find(player.guid());
    if (last != last_proposal_ms_.end() && now - last->second < settings_.trade_proposal_cooldown_ms) {
        return reject(TradeReason::TRADE_REASON_RATE_LIMITED);
    }
    last_proposal_ms_[player.guid()] = now;
    if (is_trading(player) || is_trading(*target)) return reject(TradeReason::TRADE_REASON_BUSY);
    if (TradeReason problem = pair_problem(player, *target); problem != TradeReason::TRADE_REASON_NONE) return reject(problem);
    if (auto* social = world_.services().get<ISocial>(); social && social->is_ignoring(*target, player)) {
        return reject(TradeReason::TRADE_REASON_IGNORED);
    }

    TradeWindow window;
    window.id = next_id_++;
    window.initiator = player.guid();
    window.target = target->guid();
    window.last_change_ms = now;
    window_of_[window.initiator] = window.id;
    window_of_[window.target] = window.id;
    auto& stored = windows_.emplace(window.id, window).first->second;
    send_status(player, stored, TradeStatus::TRADE_PROPOSED, TradeReason::TRADE_REASON_NONE);
    send_status(*target, stored, TradeStatus::TRADE_PROPOSED, TradeReason::TRADE_REASON_NONE);
}

void TradeService::handle_begin(Player& player, std::uint64_t trade_id) {
    auto it = window_of_.find(player.guid());
    if (it == window_of_.end() || it->second != trade_id) return;
    TradeWindow& window = windows_.at(trade_id);
    if (window.open || window.target != player.guid()) return;
    Player* initiator = world_.find_player(window.initiator);
    if (!initiator) return close(window, TradeStatus::TRADE_CANCELLED, TradeReason::TRADE_REASON_LOGGED_OUT);
    if (TradeReason problem = pair_problem(*initiator, player); problem != TradeReason::TRADE_REASON_NONE) {
        return close(window, TradeStatus::TRADE_CANCELLED, problem);
    }
    window.open = true;
    window.opened_at_ms = window.last_change_ms = world_.now_ms();
    send_status(*initiator, window, TradeStatus::TRADE_OPEN, TradeReason::TRADE_REASON_NONE);
    send_status(player, window, TradeStatus::TRADE_OPEN, TradeReason::TRADE_REASON_NONE);
    send_update(window);
}

TradeWindow* TradeService::open_window(Player& player, std::uint64_t trade_id) {
    auto it = window_of_.find(player.guid());
    if (it == window_of_.end() || it->second != trade_id) return nullptr;  // R16
    TradeWindow& window = windows_.at(trade_id);
    return window.open ? &window : nullptr;
}

void TradeService::handle_set_item(Player& player, std::uint64_t trade_id, std::uint8_t slot, std::uint32_t item_entry,
                                   std::uint32_t count) {
    TradeWindow* window = open_window(player, trade_id);
    if (!window) return;
    if (slot >= kTradeSlots || count == 0) return send_status(player, *window, TradeStatus::TRADE_OPEN, TradeReason::TRADE_REASON_BAD_SLOT);
    TradeOffer& offer = window->offer_of(player.guid());
    TradeOffer without = offer;  // the check counts the other slots plus the new one
    without.slots[slot].reset();
    if (TradeReason problem = item_problem(player, without, item_entry, count); problem != TradeReason::TRADE_REASON_NONE) {
        return send_status(player, *window, TradeStatus::TRADE_OPEN, problem);
    }
    offer.slots[slot] = TradeItem{item_entry, count};
    changed(*window);
}

void TradeService::handle_clear_item(Player& player, std::uint64_t trade_id, std::uint8_t slot) {
    TradeWindow* window = open_window(player, trade_id);
    if (!window || slot >= kTradeSlots) return;
    TradeOffer& offer = window->offer_of(player.guid());
    if (!offer.slots[slot]) return;
    offer.slots[slot].reset();
    changed(*window);
}

void TradeService::handle_set_money(Player& player, std::uint64_t trade_id, std::uint64_t amount) {
    TradeWindow* window = open_window(player, trade_id);
    if (!window) return;
    TradeOffer& offer = window->offer_of(player.guid());
    if (amount == offer.money) return;
    money_.release(player, offer.money);  // R18: the new amount is reserved instead of the old one
    if (!money_.reserve(player, amount)) {
        money_.reserve(player, offer.money);
        return send_status(player, *window, TradeStatus::TRADE_OPEN, TradeReason::TRADE_REASON_NOT_ENOUGH_MONEY);
    }
    offer.money = amount;
    changed(*window);
}

void TradeService::handle_accept(Player& player, std::uint64_t trade_id, std::uint32_t revision) {
    TradeWindow* window = open_window(player, trade_id);
    if (!window || revision != window->revision) return;  // R20: an old revision is ignored
    if (world_.now_ms() < window->accept_unlock_at_ms) {  // R19
        return send_status(player, *window, TradeStatus::TRADE_OPEN, TradeReason::TRADE_REASON_ACCEPT_LOCKED);
    }
    window->offer_of(player.guid()).accepted = true;
    if (window->initiator_offer.accepted && window->target_offer.accepted) return try_commit(*window);
    if (Player* other = world_.find_player(window->other_of(player.guid()))) {
        send_status(*other, *window, TradeStatus::TRADE_ACCEPTED_BY_OTHER, TradeReason::TRADE_REASON_NONE);
    }
    send_update(*window);
}

void TradeService::handle_unaccept(Player& player, std::uint64_t trade_id) {
    TradeWindow* window = open_window(player, trade_id);
    if (!window) return;
    window->offer_of(player.guid()).accepted = false;
    send_update(*window);
}

void TradeService::handle_cancel(Player& player, std::uint64_t trade_id) {
    auto it = window_of_.find(player.guid());
    if (it == window_of_.end() || it->second != trade_id) return;
    TradeWindow& window = windows_.at(trade_id);
    const bool declined = !window.open && window.target == player.guid();
    close(window, TradeStatus::TRADE_CANCELLED, declined ? TradeReason::TRADE_REASON_DECLINED : TradeReason::TRADE_REASON_CANCELLED);
}

// --------------------------------------------------------------- rules ---

TradeReason TradeService::pair_problem(const Player& a, const Player& b) const {
    if (a.position.map_id != b.position.map_id || centre_distance(a, b) > settings_.trade_range) return TradeReason::TRADE_REASON_TOO_FAR;
    if (a.faction != b.faction) return TradeReason::TRADE_REASON_OTHER_FACTION;
    auto* stats = world_.services().get<IUnitStats>();
    auto* death = world_.services().get<IDeath>();
    for (const Player* p : {&a, &b}) {
        if ((stats && !stats->is_alive(*p)) || (death && death->is_ghost(*p))) return TradeReason::TRADE_REASON_DEAD;
    }
    if (auto* combat = world_.services().get<ICombat>(); combat && (combat->in_combat(a) || combat->in_combat(b))) {
        return TradeReason::TRADE_REASON_IN_COMBAT;
    }
    return TradeReason::TRADE_REASON_NONE;
}

// Can `player` offer `extra` more of `item_entry` on top of what `offer` has? (R17)
TradeReason TradeService::item_problem(const Player& player, const TradeOffer& offer, std::uint32_t item_entry,
                                       std::uint32_t extra) const {
    auto* inventory = world_.services().get<IInventory>();
    auto* items = world_.services().get<IItems>();
    const ItemInfo* info = items ? items->info(item_entry) : nullptr;
    if (!inventory || !info) return TradeReason::TRADE_REASON_ITEM_NOT_FOUND;
    const std::uint32_t wanted = offer.count_of(item_entry) + extra;
    if (info->bonding == static_cast<std::uint8_t>(ItemBonding::on_pickup) || info->bonding == static_cast<std::uint8_t>(ItemBonding::quest)) {
        return TradeReason::TRADE_REASON_ITEM_BOUND;
    }
    // Bound-on-equip/use items that were already bound: only the unbound instances count.
    std::uint32_t known = 0, unbound = 0;
    for (const ItemInstance* instance : items->instances(player)) {
        if (instance->entry != item_entry) continue;
        known += instance->count;
        if (!instance->bound) unbound += instance->count;
    }
    if (known > 0 && unbound < wanted) return TradeReason::TRADE_REASON_ITEM_BOUND;
    if (inventory->count_item(player, item_entry) < wanted) return TradeReason::TRADE_REASON_ITEM_NOT_FOUND;
    return TradeReason::TRADE_REASON_NONE;
}

void TradeService::changed(TradeWindow& window) {
    ++window.revision;  // R19
    window.initiator_offer.accepted = window.target_offer.accepted = false;
    window.last_change_ms = world_.now_ms();
    window.accept_unlock_at_ms = window.last_change_ms + settings_.trade_accept_lock_ms;
    send_update(window);
}

// -------------------------------------------------------------- commit ---

TradeReason TradeService::validate_commit(TradeWindow& window, Player& a, Player& b) const {
    if (TradeReason problem = pair_problem(a, b); problem != TradeReason::TRADE_REASON_NONE) return problem;
    auto* inventory = world_.services().get<IInventory>();
    if (!inventory) return TradeReason::TRADE_REASON_COMMIT_FAILED;
    const TradeOffer& offer_a = window.initiator_offer;
    const TradeOffer& offer_b = window.target_offer;
    for (const auto& [entry, count] : totals(offer_a)) {
        if (auto problem = item_problem(a, offer_a, entry, 0); problem != TradeReason::TRADE_REASON_NONE) return problem;
        if (!inventory->can_store(b, entry, count)) return TradeReason::TRADE_REASON_INV_FULL;
    }
    for (const auto& [entry, count] : totals(offer_b)) {
        if (auto problem = item_problem(b, offer_b, entry, 0); problem != TradeReason::TRADE_REASON_NONE) return problem;
        if (!inventory->can_store(a, entry, count)) return TradeReason::TRADE_REASON_INV_FULL;
    }
    if (money_.money(a) < offer_a.money || money_.money(b) < offer_b.money) return TradeReason::TRADE_REASON_NOT_ENOUGH_MONEY;
    if (money_.money(a) - offer_a.money > kMaxMoney - offer_b.money || money_.money(b) - offer_b.money > kMaxMoney - offer_a.money) {
        return TradeReason::TRADE_REASON_MONEY_CAP;
    }
    return TradeReason::TRADE_REASON_NONE;
}

bool TradeService::move_everything(TradeWindow& window, Player& a, Player& b) {
    auto* inventory = world_.services().get<IInventory>();
    std::vector<std::function<void()>> undo;
    bool released = false;
    auto rollback = [&] {
        for (auto it = undo.rbegin(); it != undo.rend(); ++it) (*it)();
        if (released) {  // close() releases them again
            money_.reserve(a, window.initiator_offer.money);
            money_.reserve(b, window.target_offer.money);
        }
        return false;
    };

    // 1. Each side gives its items...
    for (auto [from, offer] : {std::pair{&a, &window.initiator_offer}, std::pair{&b, &window.target_offer}}) {
        for (const auto& [entry, count] : totals(*offer)) {
            if (!inventory->remove_item(*from, entry, count)) return rollback();
            undo.push_back([inventory, from, entry, count] { inventory->add_item(*from, entry, count); });
        }
    }
    // 2. ...and receives the other's.
    for (auto [to, offer] : {std::pair{&a, &window.target_offer}, std::pair{&b, &window.initiator_offer}}) {
        for (const auto& [entry, count] : totals(*offer)) {
            if (!inventory->add_item(*to, entry, count).ok) return rollback();
            undo.push_back([inventory, to, entry, count] { inventory->remove_item(*to, entry, count); });
        }
    }
    // 3. Money: the reservations end and each one gets the net difference.
    money_.release(a, window.initiator_offer.money);
    money_.release(b, window.target_offer.money);
    released = true;
    const auto net_a = static_cast<std::int64_t>(window.target_offer.money) - static_cast<std::int64_t>(window.initiator_offer.money);
    for (auto [player, delta] : {std::pair{&a, net_a}, std::pair{&b, -net_a}}) {
        if (!money_.modify_money(*player, delta, MoneyReason::trade, window.id)) return rollback();
        undo.push_back([this, player, delta, &window] { money_.modify_money(*player, -delta, MoneyReason::trade, window.id); });
    }
    return true;
}

void TradeService::try_commit(TradeWindow& window) {
    Player* a = world_.find_player(window.initiator);
    Player* b = world_.find_player(window.target);
    if (!a || !b) return close(window, TradeStatus::TRADE_CANCELLED, TradeReason::TRADE_REASON_LOGGED_OUT);
    if (TradeReason problem = validate_commit(window, *a, *b); problem != TradeReason::TRADE_REASON_NONE) {
        return close(window, TradeStatus::TRADE_CANCELLED, problem);  // R22
    }
    committing_ = true;
    const bool moved = move_everything(window, *a, *b);
    committing_ = false;
    if (!moved) {
        metrics().increment("trade_commit_failed_total.memory");
        log::warn("trade.commit_failed", {{"trade_id", window.id}, {"guard", "memory"}});
        return close(window, TradeStatus::TRADE_CANCELLED, TradeReason::TRADE_REASON_COMMIT_FAILED);
    }
    persist(window, *a, *b);
    log::info("trade.completed", {{"trade_id", window.id},
                                  {"a_guid", window.initiator.raw},
                                  {"b_guid", window.target.raw},
                                  {"a_money", window.initiator_offer.money},
                                  {"b_money", window.target_offer.money},
                                  {"a_items", items_json(window.initiator_offer)},
                                  {"b_items", items_json(window.target_offer)},
                                  {"revision", window.revision},
                                  {"duration_ms", world_.now_ms() - window.opened_at_ms}});
    close(window, TradeStatus::TRADE_COMPLETE, TradeReason::TRADE_REASON_NONE);
}

// Both characters (every CharacterPart) and the trade_log row in ONE transaction (R21, R25).
void TradeService::persist(const TradeWindow& window, const Player& a, const Player& b) {
    std::vector<CharacterPart::Write> writes;
    for (const Player* player : {&a, &b}) {
        for (const auto& part : world_.characters().parts()) {
            if (part.snapshot) writes.push_back(part.snapshot(*player));
        }
    }
    struct Row {
        std::int64_t id, a, b, a_money, b_money;
        std::string a_items, b_items;
        std::uint32_t revision;
    };
    Row row{static_cast<std::int64_t>(window.id), static_cast<std::int64_t>(window.initiator.counter()),
            static_cast<std::int64_t>(window.target.counter()), static_cast<std::int64_t>(window.initiator_offer.money),
            static_cast<std::int64_t>(window.target_offer.money), items_json(window.initiator_offer),
            items_json(window.target_offer), window.revision};
    auto ok = std::make_shared<bool>(true);
    world_.characters_db().post(
        [writes = std::move(writes), row, ok](db::Database& db) {
            try {
                db::Transaction tx(db);
                for (const auto& write : writes) {
                    if (write) write(db);
                }
                db.prepare(
                      "INSERT INTO trade_log (trade_id, at, a_guid, b_guid, a_money, b_money, a_items, b_items, revision, result)"
                      " VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, 'COMPLETE')")
                    .bind(1, row.id)
                    .bind(2, db::unix_now())
                    .bind(3, row.a)
                    .bind(4, row.b)
                    .bind(5, row.a_money)
                    .bind(6, row.b_money)
                    .bind(7, row.a_items)
                    .bind(8, row.b_items)
                    .bind(9, row.revision)
                    .run();
                tx.commit();
            } catch (const std::exception& e) {
                *ok = false;
                log::error("trade.commit_failed", {{"trade_id", row.id}, {"guard", "database"}, {"error", e.what()}});
            }
        },
        [this, ok, ga = a.guid(), gb = b.guid()] {
            if (*ok) return;
            metrics().increment("trade_commit_failed_total.database");
            auto* persistence = world_.services().get<IPersistence>();  // retry the normal saves
            for (ObjectGuid guid : {ga, gb}) {
                if (Player* p = world_.find_player(guid); p && persistence) persistence->request_save(*p);
            }
        });
}

void TradeService::close(TradeWindow& window, TradeStatus status, TradeReason reason) {
    const std::uint64_t id = window.id;
    for (ObjectGuid guid : {window.initiator, window.target}) {
        window_of_.erase(guid);
        Player* player = world_.find_player(guid);
        if (!player) continue;
        money_.release(*player, window.offer_of(guid).money);
        send_status(*player, window, status, reason);
    }
    if (status == TradeStatus::TRADE_COMPLETE) {
        metrics().increment("trades_total.complete");
    } else {
        metrics().increment("trades_total.cancelled");
        log::info("trade.cancelled", {{"trade_id", id}, {"reason", static_cast<int>(reason)}});
    }
    windows_.erase(id);  // `window` is gone after this line
}

// ------------------------------------------------------------- packets ---

void TradeService::send_status(const Player& player, const TradeWindow& window, TradeStatus status, TradeReason reason) {
    ByteBuffer b;
    b.write_u64(window.id);
    b.write_u8(static_cast<std::uint8_t>(status));
    b.write_u8(static_cast<std::uint8_t>(reason));
    b.write_u64(window.other_of(player.guid()).raw);
    world_.send_to(player, {Opcode::SMSG_TRADE_STATUS, std::move(b)});
}

void TradeService::send_status(Player& player, std::uint64_t trade_id, TradeStatus status, TradeReason reason, ObjectGuid other) {
    ByteBuffer b;
    b.write_u64(trade_id);
    b.write_u8(static_cast<std::uint8_t>(status));
    b.write_u8(static_cast<std::uint8_t>(reason));
    b.write_u64(other.raw);
    world_.send_to(player, {Opcode::SMSG_TRADE_STATUS, std::move(b)});
}

void TradeService::send_update(const TradeWindow& window) {
    const std::uint64_t now = world_.now_ms();
    const auto unlock_in = static_cast<std::uint32_t>(window.accept_unlock_at_ms > now ? window.accept_unlock_at_ms - now : 0);
    for (ObjectGuid guid : {window.initiator, window.target}) {
        Player* player = world_.find_player(guid);
        if (!player) continue;
        const bool is_initiator = guid == window.initiator;
        ByteBuffer b;
        b.write_u64(window.id);
        b.write_u32(window.revision);
        b.write_u32(unlock_in);
        write_offer(b, is_initiator ? window.initiator_offer : window.target_offer);
        write_offer(b, is_initiator ? window.target_offer : window.initiator_offer);
        world_.send_to(*player, {Opcode::SMSG_TRADE_UPDATE, std::move(b)});
    }
}

}  // namespace tf::s11
