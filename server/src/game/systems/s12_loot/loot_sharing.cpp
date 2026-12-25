// How a group shares a corpse (docs/sistemas/12-botin.md, R16-R27).
//
//   it dies      -> the method of the group is fixed, and whose turn it is
//   it is opened -> what is good (threshold or better) starts to be rolled
//   CMSG_LOOT_ROLL, or 60 s   -> the winner gets it: bags, or else a letter
//   CMSG_LOOT_MASTER_GIVE     -> the master looter gives it to somebody
//
// Free for all rolls nothing. In the others, what is not good is for whose
// turn it is until it closes the window; then, for anybody in the group.
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s09_items.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/core/contracts/s11_mail.hpp"
#include "game/core/contracts/s11_money.hpp"
#include "game/core/contracts/s15_social.hpp"
#include "game/core/contracts/s16_quests.hpp"
#include "game/core/kill_credit.hpp"
#include "game/systems/s12_loot/loot_service.hpp"
#include "game/world.hpp"

#include <algorithm>

namespace tf::loot {

namespace {

bool contains(const std::vector<ObjectGuid>& guids, ObjectGuid guid) {
    return std::find(guids.begin(), guids.end(), guid) != guids.end();
}

const char* name_of(LootRollChoice choice) {
    switch (choice) {
        case LootRollChoice::LOOT_ROLL_NEED: return "need";
        case LootRollChoice::LOOT_ROLL_GREED: return "greed";
        case LootRollChoice::LOOT_ROLL_PASS: break;
    }
    return "pass";
}

}  // namespace

// --------------------------------------------------------------- set up ---

void LootService::set_up_sharing(CorpseLoot& loot, const CreatureKilled& event) {
    const auto* social = world_.services().get<ISocial>();
    if (!social || loot.group.size() < 2) return;
    loot.group_id = event.tapped_group;
    if (const Player* player = world_.find_player(event.tapped_by); player && loot.group_id == 0) loot.group_id = social->group_id(*player);
    for (ObjectGuid guid : loot.group) {
        const Player* member = world_.find_player(guid);
        if (member && is_near(loot, *member)) loot.eligible.push_back(guid);
    }
    if (loot.eligible.empty()) return;  // whoever comes first
    if (social->group_members(loot.group_id).empty()) {  // it broke up during the fight: as any new group
        loot.method = LootMethod::LOOT_NEED_GREED;
        loot.threshold = static_cast<std::uint8_t>(ItemQuality::uncommon);
    } else {
        loot.method = static_cast<LootMethod>(social->group_loot_method(loot.group_id));
        loot.threshold = social->group_loot_threshold(loot.group_id);
    }
    if (!loot.shared()) return;

    loot.master = social->group_master_looter(loot.group_id);
    loot.turn = next_turn(loot.group_id, loot.eligible);
    if (loot.eligible.size() > 1) {  // alone, everything is its own
        const auto* items = world_.services().get<IItems>();
        for (auto& slot : loot.slots) {
            const ItemInfo* item = items ? items->info(slot.item_id) : nullptr;
            slot.good = slot.quest == 0 && item && static_cast<std::uint8_t>(item->quality) >= loot.threshold;
        }
    }
    if (loot.method == LootMethod::LOOT_MASTER && !contains(loot.eligible, loot.master)) loot.method = LootMethod::LOOT_NEED_GREED;
}

// The one that has waited longest; among equals, the first to join.
ObjectGuid LootService::next_turn(std::uint32_t group_id, const std::vector<ObjectGuid>& eligible) {
    auto& last = turns_[group_id];
    const auto next = *std::min_element(eligible.begin(), eligible.end(), [&](ObjectGuid a, ObjectGuid b) { return last[a] < last[b]; });
    last[next] = ++turn_count_;
    return next;
}

void LootService::on_group_changed(std::uint32_t group_id) {
    const auto* social = world_.services().get<ISocial>();
    if (social && social->group_members(group_id).empty()) turns_.erase(group_id);
}

// ---------------------------------------------------------- who may what ---

bool LootService::is_near(const CorpseLoot& loot, const Player& player) const { return distance(loot, player) <= kKillShareTiles; }

bool LootService::is_free_for_all(const CorpseLoot& loot) const {
    return !loot.shared() || (config_.free_for_all_ms > 0 && world_.now_ms() >= loot.created_ms + config_.free_for_all_ms);
}

bool LootService::gives(const CorpseLoot& loot, const LootSlot& slot, const Player& player) const {
    return loot.method == LootMethod::LOOT_MASTER && slot.good && slot.state == LootSlotState::LOOT_SLOT_AVAILABLE &&
           player.guid() == loot.master;
}

bool LootService::can_take(const CorpseLoot& loot, const LootSlot& slot, const Player& player) const {
    if (slot.state == LootSlotState::LOOT_SLOT_ASSIGNED) return slot.winner == player.guid();
    if (slot.state != LootSlotState::LOOT_SLOT_AVAILABLE || !has_rights(loot, player)) return false;
    if (slot.quest != 0) {  // in every mode (R27b)
        const auto* quests = world_.services().get<IQuests>();
        return quests && quests->has_quest(player, slot.quest);
    }
    if (is_free_for_all(loot)) return true;
    return !slot.good && (loot.turn.empty() || loot.turn == player.guid());
}

bool LootService::can_see(const CorpseLoot& loot, const LootSlot& slot, const Player& player) const {
    if (slot.state == LootSlotState::LOOT_SLOT_ROLLING) return contains(loot.eligible, player.guid());
    return can_take(loot, slot, player) || gives(loot, slot, player);
}

bool LootService::can_open(const CorpseLoot& loot, const Player& player) const {
    if (!has_rights(loot, player)) return false;
    if (is_free_for_all(loot) && (loot.empty() || (loot.money > 0 && !loot.money_taken))) return true;
    if (loot.money > 0 && !loot.money_taken && (loot.turn.empty() || loot.turn == player.guid())) return true;
    return std::any_of(loot.slots.begin(), loot.slots.end(), [&](const LootSlot& slot) {
        const bool to_roll = slot.good && slot.state == LootSlotState::LOOT_SLOT_AVAILABLE && loot.method != LootMethod::LOOT_MASTER;
        return can_see(loot, slot, player) || (to_roll && contains(loot.eligible, player.guid()));
    });
}

// ---------------------------------------------------------------- rolls ---

void LootService::start_rolls(CorpseLoot& loot) {
    if (is_free_for_all(loot) || loot.method == LootMethod::LOOT_MASTER) return;
    bool started = false;
    for (std::size_t i = 0; i < loot.slots.size(); ++i) {
        LootSlot& slot = loot.slots[i];
        if (!slot.good || slot.state != LootSlotState::LOOT_SLOT_AVAILABLE) continue;
        slot.state = LootSlotState::LOOT_SLOT_ROLLING;
        started = true;
        LootRoll roll;
        roll.loot_id = loot.loot_id;
        roll.slot = static_cast<std::uint8_t>(i);
        roll.ends_ms = world_.now_ms() + config_.roll_ms;
        for (ObjectGuid guid : loot.eligible) roll.participants.push_back({guid, false, {}, 0});
        const auto id = next_roll_id_++;
        auto& stored = rolls_.emplace(id, std::move(roll)).first->second;
        for (auto& who : stored.participants) {
            if (Player* player = world_.find_player(who.guid)) send_start_roll(*player, id, stored, who);
        }
    }
    if (started) refresh_viewers(loot);
}

void LootService::send_start_roll(Player& player, std::uint32_t roll_id, const LootRoll& roll, LootRoll::Participant& who) {
    const CorpseLoot* loot = find_loot(roll.loot_id);
    if (!loot) return;
    const auto item_id = loot->slots[roll.slot].item_id;
    const auto* items = world_.services().get<IItems>();
    const ItemInfo* item = items ? items->info(item_id) : nullptr;
    who.can_need = !item || item->inventory_type == 0 || items->can_use(player, item_id);  // R22
    const auto now = world_.now_ms();
    ByteBuffer b;
    b.write_u32(roll_id);
    b.write_u32(roll.loot_id);
    b.write_u8(roll.slot);
    b.write_u32(item_id);
    b.write_u32(loot->slots[roll.slot].count);
    b.write_u32(static_cast<std::uint32_t>(roll.ends_ms > now ? roll.ends_ms - now : 0));
    b.write_u8(who.can_need ? 1 : 0);
    world_.send_to(player, {Opcode::SMSG_LOOT_START_ROLL, std::move(b)});
}

namespace {

Packet roll_packet(std::uint32_t roll_id, const LootRoll::Participant& who) {
    ByteBuffer b;
    b.write_u32(roll_id);
    b.write_u64(who.guid.raw);
    b.write_u8(static_cast<std::uint8_t>(*who.choice));
    b.write_u8(who.number);
    return {Opcode::SMSG_LOOT_ROLL, std::move(b)};
}

void send_to_all(World& world, const LootRoll& roll, const Packet& packet) {
    for (const auto& who : roll.participants) {
        if (Player* player = world.find_player(who.guid)) world.send_to(*player, packet);
    }
}

}  // namespace

void LootService::handle_roll(Player& player, std::uint32_t roll_id, std::uint8_t choice) {
    auto it = rolls_.find(roll_id);
    LootRoll::Participant* mine = nullptr;
    if (it != rolls_.end()) {
        for (auto& who : it->second.participants) {
            if (who.guid == player.guid()) mine = &who;
        }
    }
    if (!mine || mine->choice || choice > static_cast<std::uint8_t>(LootRollChoice::LOOT_ROLL_GREED) ||
        (choice == static_cast<std::uint8_t>(LootRollChoice::LOOT_ROLL_NEED) && !mine->can_need)) {
        metrics().increment("loot.roll_rejected");
        return;
    }
    mine->choice = static_cast<LootRollChoice>(choice);
    const auto& participants = it->second.participants;
    send_to_all(world_, it->second, roll_packet(roll_id, *mine));
    if (std::all_of(participants.begin(), participants.end(), [](const auto& who) { return who.choice.has_value(); })) resolve_roll(roll_id);
}

void LootService::resolve_roll(std::uint32_t roll_id) {
    auto node = rolls_.extract(roll_id);
    if (node.empty()) return;
    LootRoll& roll = node.mapped();
    CorpseLoot* loot = find_loot(roll.loot_id);
    if (!loot) return;  // finish() waits for the rolls: it cannot happen
    LootSlot& slot = loot->slots[roll.slot];
    loot->was_rolled = true;  // time to take what nobody wanted
    loot->expires_ms = std::max(loot->expires_ms, world_.now_ms() + config_.roll_ms);
    std::string choices;  // of everybody, to look into a complaint
    for (const auto& who : roll.participants) {
        choices += (choices.empty() ? "" : " ") + std::to_string(who.guid.raw) + ":" + (who.choice ? name_of(*who.choice) : "none");
    }

    std::vector<LootRoll::Participant*> best;
    for (const auto wanted : {LootRollChoice::LOOT_ROLL_NEED, LootRollChoice::LOOT_ROLL_GREED}) {
        if (!best.empty()) break;
        for (auto& who : roll.participants) {
            if (who.choice == wanted) best.push_back(&who);
        }
    }
    if (best.empty()) {  // R24
        slot.state = LootSlotState::LOOT_SLOT_AVAILABLE;
        slot.good = false;
        metrics().increment("rolls_total.passed");
        log::info("loot.roll", {{"roll_id", roll_id}, {"loot_id", loot->loot_id}, {"entry", slot.item_id}, {"choices", choices}, {"winner_guid", 0}});
        ByteBuffer b;
        b.write_u32(roll_id);
        send_to_all(world_, roll, {Opcode::SMSG_LOOT_ALL_PASSED, std::move(b)});
        refresh_viewers(*loot);
        after_change(*loot);
        return;
    }

    // Seeded by the loot, which is in the log: the same roll can be repeated.
    Rng rng(loot->seed ^ (0x9E3779B97F4A7C15ull * (roll.slot + 1ull)));
    std::string numbers;
    do {
        std::uint8_t top = 0;
        for (auto* who : best) {
            who->number = static_cast<std::uint8_t>(rng.between(1, 100));
            top = std::max(top, who->number);
            send_to_all(world_, roll, roll_packet(roll_id, *who));
            numbers += (numbers.empty() ? "" : " ") + std::to_string(who->guid.raw) + ":" + std::to_string(who->number);
        }
        std::erase_if(best, [top](const auto* who) { return who->number != top; });
    } while (best.size() > 1);
    const LootRoll::Participant& winner = *best.front();

    slot.state = LootSlotState::LOOT_SLOT_ASSIGNED;
    slot.winner = winner.guid;
    metrics().increment(std::string("rolls_total.") + name_of(*winner.choice));
    log::info("loot.roll", {{"roll_id", roll_id}, {"loot_id", loot->loot_id}, {"entry", slot.item_id}, {"choices", choices}, {"numbers", numbers}, {"winner_guid", winner.guid.raw}});

    const Player* here = world_.find_player(winner.guid);
    const auto* inventory = world_.services().get<IInventory>();
    ByteBuffer b;
    b.write_u32(roll_id);
    b.write_u64(winner.guid.raw);
    b.write_u8(static_cast<std::uint8_t>(*winner.choice));
    b.write_u8(winner.number);
    b.write_u8(here && inventory && inventory->can_store(*here, slot.item_id, slot.count) ? 0 : 1);
    send_to_all(world_, roll, {Opcode::SMSG_LOOT_ROLL_WON, std::move(b)});
    deliver_prize(*loot, roll.slot);
    after_change(*loot);
}

// R25: bags, or a letter. Without mail and without its winner, it waits (ASSIGNED).
void LootService::deliver_prize(CorpseLoot& loot, std::uint8_t index) {
    LootSlot& slot = loot.slots[index];
    const LootItem prize{slot.item_id, slot.count};
    if (Player* player = world_.find_player(slot.winner)) {
        slot.state = LootSlotState::LOOT_SLOT_TAKING;
        hand_over(*player, {prize}, 0, loot.corpse);
    } else {
        auto* mail = world_.services().get<IMail>();
        SystemMail letter;
        letter.receiver = slot.winner;
        letter.subject = "mail.loot_won";
        letter.items.push_back({prize.item_id, prize.count});
        if (!mail || !mail->send_system_mail(letter)) return;
        log::info("loot.mailed_overflow", {{"loot_id", loot.loot_id}, {"character_guid", slot.winner.raw}, {"items", 1}, {"money", 0}});
    }
    item_gone(loot, index, slot.winner, "ROLL");
}

void LootService::item_gone(CorpseLoot& loot, std::uint8_t index, ObjectGuid who, const char* mode) {
    LootSlot& slot = loot.slots[index];
    slot.state = LootSlotState::LOOT_SLOT_TAKEN;
    ByteBuffer b;
    b.write_u32(loot.loot_id);
    b.write_u8(index);
    send_to_viewers(loot, {Opcode::SMSG_LOOT_REMOVED, std::move(b)});
    log::info("loot.taken", {{"loot_id", loot.loot_id},
                             {"loot_slot", static_cast<int>(index)},
                             {"entry", slot.item_id},
                             {"count", slot.count},
                             {"character_guid", who.raw},
                             {"mode", mode}});
}

// What was only for one is now for anybody: who is looking has to see it.
void LootService::end_turn(CorpseLoot& loot) {
    loot.turn = {};
    if (!loot.empty()) refresh_viewers(loot);
}

void LootService::refresh_viewers(const CorpseLoot& loot) {
    for (ObjectGuid viewer : loot.viewers) {
        if (Player* player = world_.find_player(viewer)) send_response(*player, loot.corpse, LootResult::LOOT_OK, &loot);
    }
}

// -------------------------------------------------------- master looter ---

bool LootService::master_is_here(const CorpseLoot& loot) const {
    const Player* master = world_.find_player(loot.master);
    const auto* social = world_.services().get<ISocial>();
    return master && social && social->group_id(*master) == loot.group_id;
}

void LootService::send_master_list(Player& player, const CorpseLoot& loot) {
    std::vector<ObjectGuid> candidates;
    for (ObjectGuid guid : loot.eligible) {
        const Player* member = world_.find_player(guid);
        if (member && is_near(loot, *member)) candidates.push_back(guid);
    }
    ByteBuffer b;
    b.write_u32(loot.loot_id);
    b.write_u8(loot.threshold);
    b.write_u8(static_cast<std::uint8_t>(candidates.size()));
    for (ObjectGuid guid : candidates) b.write_u64(guid.raw);
    world_.send_to(player, {Opcode::SMSG_LOOT_MASTER_LIST, std::move(b)});
}

void LootService::handle_master_give(Player& player, std::uint32_t request_id, std::uint32_t loot_id, std::uint8_t index,
                                     ObjectGuid target) {
    CorpseLoot* loot = nullptr;
    LootResult result = check_window(player, loot_id, loot);
    Player* receiver = world_.find_player(target);
    if (result == LootResult::LOOT_OK) {
        if (index >= loot->slots.size()) result = LootResult::LOOT_FAILED;
        else if (loot->slots[index].state == LootSlotState::LOOT_SLOT_TAKEN) result = LootResult::LOOT_ALREADY_TAKEN;
        else if (!gives(*loot, loot->slots[index], player)) result = LootResult::LOOT_NO_RIGHTS;
        else if (!receiver || !contains(loot->eligible, target) || !is_near(*loot, *receiver)) result = LootResult::LOOT_BAD_TARGET;
    }
    if (result == LootResult::LOOT_OK) {
        LootSlot& slot = loot->slots[index];
        auto* inventory = world_.services().get<IInventory>();
        slot.state = LootSlotState::LOOT_SLOT_TAKING;
        if (!inventory || !inventory->add_item(*receiver, slot.item_id, slot.count, false).ok) {
            slot.state = LootSlotState::LOOT_SLOT_AVAILABLE;
            result = LootResult::LOOT_INV_FULL;
        } else {
            world_.events().publish(ItemLooted{target, slot.item_id, slot.count, loot->corpse});
            log::info("loot.master_give", {{"loot_id", loot_id}, {"entry", slot.item_id}, {"target_guid", target.raw}});
            item_gone(*loot, index, target, "MASTER");
        }
    }
    if (result != LootResult::LOOT_OK) return send_failed(player, request_id, loot_id, index, result);
    after_change(*loot);
}

// ---------------------------------------------------------------- money ---

// R16: equal parts for those of the group who are near; what is left over, to
// whoever takes it. Alone, all of it (R15).
LootResult LootService::split_money(Player& player, CorpseLoot& loot) {
    std::vector<Player*> others;
    if (contains(loot.group, player.guid())) {
        for (ObjectGuid guid : loot.group) {
            Player* member = world_.find_player(guid);
            if (member && member != &player && is_near(loot, *member)) others.push_back(member);
        }
    }
    const std::uint64_t share = loot.money / (others.size() + 1);
    const std::uint64_t mine = loot.money - share * others.size();
    auto* wallet = world_.services().get<IMoney>();
    if (!wallet || !wallet->modify_money(player, static_cast<std::int64_t>(mine), MoneyReason::loot)) return LootResult::LOOT_FAILED;
    const auto notify = [&](Player& who, std::uint64_t amount) {
        ByteBuffer b;
        b.write_u32(static_cast<std::uint32_t>(amount));
        b.write_u8(others.empty() ? 0 : 1);
        world_.send_to(who, {Opcode::SMSG_LOOT_MONEY_NOTIFY, std::move(b)});
    };
    notify(player, mine);
    if (share > 0) {
        for (Player* member : others) {
            hand_over(*member, {}, share, loot.corpse);
            notify(*member, share);
        }
    }
    if (!others.empty()) log::info("loot.money_split", {{"loot_id", loot.loot_id}, {"amount", loot.money}, {"members", others.size() + 1}});
    return LootResult::LOOT_OK;
}

// ----------------------------------------------------------------- tick ---

void LootService::update_sharing() {
    std::vector<std::uint32_t> ended;
    for (const auto& [id, roll] : rolls_) {
        if (world_.now_ms() >= roll.ends_ms) ended.push_back(id);
    }
    for (auto id : ended) resolve_roll(id);  // whoever has not chosen passes (R21)

    std::vector<std::uint32_t> changed;
    for (auto& [id, loot] : loots_) {
        if (!loot.shared()) continue;
        if (!loot.turn.empty() && !world_.find_player(loot.turn)) {
            end_turn(loot);
            changed.push_back(id);
        }
        if (loot.method == LootMethod::LOOT_MASTER && !master_is_here(loot)) {
            loot.method = LootMethod::LOOT_NEED_GREED;
            if (!loot.viewers.empty()) start_rolls(loot);
            changed.push_back(id);
        }
        for (std::size_t i = 0; i < loot.slots.size(); ++i) {
            if (loot.slots[i].state != LootSlotState::LOOT_SLOT_ASSIGNED || !world_.find_player(loot.slots[i].winner)) continue;
            deliver_prize(loot, static_cast<std::uint8_t>(i));
            changed.push_back(id);
        }
    }
    for (auto id : changed) {
        if (CorpseLoot* loot = find_loot(id)) after_change(*loot);
    }
}

}  // namespace tf::loot
