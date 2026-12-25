#include "game/systems/s16_quests/quests.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s04_experience.hpp"
#include "game/core/contracts/s07_death.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s09_items.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/core/contracts/s11_money.hpp"
#include "game/core/contracts/s12_loot.hpp"
#include "game/core/contracts/s15_social.hpp"
#include "game/core/contracts/s18_breaches.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s16_quests/reputation.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <cmath>

namespace tf::s16 {

namespace {

constexpr std::int64_t kCycleSeconds = 6 * 3600;
constexpr std::int64_t kDaySeconds = 24 * 3600;
constexpr std::uint8_t kLowLevelGap = 5;  // a quest this far below the character is trivial (gray)

const char* status_name(QuestState status) {
    switch (status) {
        case QuestState::QUEST_COMPLETE: return "complete";
        case QuestState::QUEST_FAILED: return "failed";
        default: return "incomplete";
    }
}

QuestState status_from(const std::string& name) {
    if (name == "complete") return QuestState::QUEST_COMPLETE;
    if (name == "failed") return QuestState::QUEST_FAILED;
    return QuestState::QUEST_INCOMPLETE;
}

bool contains(const std::vector<std::uint8_t>& list, std::uint8_t value) {
    return list.empty() || std::find(list.begin(), list.end(), value) != list.end();
}

float centre_distance(const Position& a, const Position& b) { return std::hypot(a.x - b.x, a.y - b.y); }

void write_rewards(ByteBuffer& b, const QuestTemplate& quest) {
    b.write_u8(static_cast<std::uint8_t>(quest.fixed_rewards.size() + quest.choice_rewards.size()));
    for (const auto& item : quest.fixed_rewards) {
        b.write_u8(0);
        b.write_u32(item.item);
        b.write_u32(item.count);
    }
    for (const auto& item : quest.choice_rewards) {
        b.write_u8(1);
        b.write_u32(item.item);
        b.write_u32(item.count);
    }
    b.write_u8(static_cast<std::uint8_t>(quest.rep_rewards.size()));
    for (const auto& rep : quest.rep_rewards) {
        b.write_u32(rep.faction_id);
        b.write_i32(rep.value);
    }
}

}  // namespace

QuestSettings QuestSettings::from(const Config& config) {
    QuestSettings s;
    s.log_size = static_cast<std::size_t>(std::clamp<std::int64_t>(config.get_int("Quests.LogSize", 20), 1, 255));
    s.interact_distance = static_cast<float>(config.get_int("Quests.InteractDistance", 3));
    s.group_kill_distance = static_cast<float>(config.get_int("Quests.GroupKillDistance", 40));
    s.brecha_tasks_per_cycle = static_cast<std::uint32_t>(config.get_int("Quests.BrechaTasksPerCycle", 2));
    s.brecha_preparation_cap_pct = static_cast<float>(config.get_int("Quests.BrechaPreparationCapPct", 10));
    s.brecha_cycle_offset_s = config.get_int("Quests.BrechaCycleOffsetSeconds", 3600);
    s.daily_reset_hour_utc = config.get_int("Quests.DailyResetHourUtc", 4);
    return s;
}

QuestLogEntry* QuestProgress::find(std::uint32_t quest_id) {
    for (auto& entry : log) {
        if (entry.quest_id == quest_id) return &entry;
    }
    return nullptr;
}

const QuestLogEntry* QuestProgress::find(std::uint32_t quest_id) const {
    for (const auto& entry : log) {
        if (entry.quest_id == quest_id) return &entry;
    }
    return nullptr;
}

QuestService::QuestService(World& world, QuestCatalog catalog, ReputationService& reputation, QuestSettings settings)
    : world_(world), catalog_(std::move(catalog)), reputation_(reputation), settings_(settings),
      base_unix_(db::unix_now()), base_ms_(world.now_ms()) {}

std::int64_t QuestService::now_s() const {
    return base_unix_ + static_cast<std::int64_t>((world_.now_ms() - base_ms_) / 1000);
}

// ------------------------------------------------------------ IQuests ---

bool QuestService::is_quest_complete(const Player& player, std::uint32_t quest_id) const {
    const auto* state = player.get<QuestProgress>();
    return state && state->rewarded.contains(quest_id);
}

bool QuestService::has_quest(const Player& player, std::uint32_t quest_id) const {
    const auto* state = player.get<QuestProgress>();
    return state && state->find(quest_id) != nullptr;
}

std::uint32_t QuestService::brecha_cycle() const {
    // The battle cycle of 18 when it is installed; otherwise the same 6-hour
    // grid computed here (bells at 00/06/12/18 in the configured offset).
    if (const auto* breaches = world_.services().get<IBreaches>()) {
        if (const auto id = breaches->current_battle_id(); id != 0) return id;
    }
    return static_cast<std::uint32_t>((now_s() + settings_.brecha_cycle_offset_s) / kCycleSeconds);
}

float QuestService::brecha_preparation_pct(std::uint32_t cycle, std::uint32_t brecha_id, Faction side) const {
    auto it = preparation_.find({cycle, brecha_id, static_cast<std::uint8_t>(side)});
    return it == preparation_.end() ? 0.0f : it->second;
}

// -------------------------------------------------------------- rules ---

bool QuestService::daily_done_today(const QuestProgress& state, std::uint32_t quest_id) const {
    auto it = state.daily.find(quest_id);
    if (it == state.daily.end()) return false;
    const auto reset = settings_.daily_reset_hour_utc * 3600;
    return (it->second - reset) / kDaySeconds == (now_s() - reset) / kDaySeconds;
}

std::uint32_t QuestService::brecha_tasks_used(const QuestProgress& state) const {
    const auto cycle = brecha_cycle();
    std::uint32_t used = 0;
    if (auto it = state.brecha_completed.find(cycle); it != state.brecha_completed.end()) used = it->second;
    for (const auto& entry : state.log) {
        const auto* quest = catalog_.find(entry.quest_id);
        if (quest && quest->brecha_task && entry.cycle_id == cycle) ++used;
    }
    return used;
}

QuestResult QuestService::can_take(const Player& player, const QuestTemplate& quest, bool check_log) const {
    if (!quest.enabled) return QuestResult::QUEST_RESULT_UNKNOWN_QUEST;
    static const QuestProgress empty;
    const auto* found = player.get<QuestProgress>();
    const QuestProgress& state = found ? *found : empty;
    if (state.find(quest.id)) return QuestResult::QUEST_RESULT_ALREADY_HAS;
    if (quest.repeat == RepeatKind::none && state.rewarded.contains(quest.id)) return QuestResult::QUEST_RESULT_ALREADY_DONE;  // R27
    if (quest.repeat == RepeatKind::daily && daily_done_today(state, quest.id)) return QuestResult::QUEST_RESULT_ALREADY_DONE;
    if (player.level < quest.min_level || !contains(quest.allowed_races, player.race_id) ||
        !contains(quest.allowed_classes, player.class_id) || (quest.side != Faction::none && quest.side != player.faction)) {
        return QuestResult::QUEST_RESULT_NOT_ELIGIBLE;
    }
    if (quest.prev_quest_id != 0 && !state.rewarded.contains(quest.prev_quest_id)) return QuestResult::QUEST_RESULT_NOT_ELIGIBLE;
    if (quest.exclusive_group != 0) {
        for (const auto* other : catalog_.all()) {
            if (other->id != quest.id && other->exclusive_group == quest.exclusive_group &&
                (state.rewarded.contains(other->id) || state.find(other->id))) {
                return QuestResult::QUEST_RESULT_NOT_ELIGIBLE;
            }
        }
    }
    if (quest.required_rep_faction != 0 && reputation_.reputation(player, quest.required_rep_faction) < quest.required_rep_min) {
        return QuestResult::QUEST_RESULT_NOT_ELIGIBLE;
    }
    if (check_log) {
        if (quest.brecha_task && brecha_tasks_used(state) >= settings_.brecha_tasks_per_cycle) {
            return QuestResult::QUEST_RESULT_BRECHA_LIMIT;  // R30
        }
        if (state.log.size() >= settings_.log_size) return QuestResult::QUEST_RESULT_LOG_FULL;  // R9
    }
    return QuestResult::QUEST_RESULT_ACCEPTED;
}

QuestGiverStatus QuestService::giver_status(Player& player, std::uint32_t npc_entry) {
    auto best = QuestGiverStatus::QUESTGIVER_NONE;
    auto raise = [&best](QuestGiverStatus s) {
        if (static_cast<std::uint8_t>(s) > static_cast<std::uint8_t>(best)) best = s;
    };
    const auto& state = progress(player);
    for (const auto* quest : catalog_.all()) {
        if (!quest->enabled) continue;
        if (quest->ender_npc == npc_entry) {
            if (const auto* entry = state.find(quest->id)) {
                raise(entry->status == QuestState::QUEST_COMPLETE ? QuestGiverStatus::QUESTGIVER_REWARD_READY
                                                                  : QuestGiverStatus::QUESTGIVER_INCOMPLETE);
            }
        }
        if (quest->starter_npc == npc_entry && can_take(player, *quest, false) == QuestResult::QUEST_RESULT_ACCEPTED) {
            const bool trivial = player.level > quest->level_for(player.level) + kLowLevelGap;
            raise(trivial ? QuestGiverStatus::QUESTGIVER_AVAILABLE_LOW_LEVEL : QuestGiverStatus::QUESTGIVER_AVAILABLE);
        }
    }
    return best;
}

std::uint32_t QuestService::scaled_xp(const QuestTemplate& quest, std::uint8_t player_level) const {
    const int gap = static_cast<int>(player_level) - static_cast<int>(quest.level_for(player_level));
    int pct = 100;
    if (gap >= 10) pct = 10;
    else if (gap == 9) pct = 20;
    else if (gap == 8) pct = 40;
    else if (gap == 7) pct = 60;
    else if (gap == 6) pct = 80;
    return quest.reward_xp * static_cast<std::uint32_t>(pct) / 100u;
}

QuestResult QuestService::accept(Player& player, const Creature& npc, std::uint32_t quest_id) {
    const auto* quest = catalog_.find(quest_id);
    if (!quest || !quest->enabled) return QuestResult::QUEST_RESULT_UNKNOWN_QUEST;
    if (quest->starter_npc != npc.entry) return QuestResult::QUEST_RESULT_NOT_ELIGIBLE;
    if (!in_reach(player, npc)) return QuestResult::QUEST_RESULT_TOO_FAR;  // R8
    if (const auto result = can_take(player, *quest); result != QuestResult::QUEST_RESULT_ACCEPTED) return result;

    // Quest items handed over on accepting (R11 destroys them on abandoning).
    auto* inventory = world_.services().get<IInventory>();
    if (!quest->start_items.empty()) {
        if (!inventory) return QuestResult::QUEST_RESULT_INVENTORY_FULL;
        for (const auto& item : quest->start_items) {
            if (!inventory->can_store(player, item.item, item.count)) return QuestResult::QUEST_RESULT_INVENTORY_FULL;
        }
    }

    auto& state = progress(player);
    QuestLogEntry entry;
    entry.quest_id = quest->id;
    for (std::uint8_t slot = 0; slot < settings_.log_size; ++slot) {
        const bool used = std::any_of(state.log.begin(), state.log.end(), [slot](const QuestLogEntry& e) { return e.slot == slot; });
        if (!used) {
            entry.slot = slot;
            break;
        }
    }
    entry.accepted_at = now_s();
    if (quest->time_limit_s > 0) entry.expires_at = entry.accepted_at + quest->time_limit_s;
    if (quest->brecha_task) entry.cycle_id = brecha_cycle();
    state.log.push_back(entry);
    const std::uint8_t slot = entry.slot;

    for (const auto& item : quest->start_items) inventory->add_item(player, item.item, item.count);

    send_result(player, quest->id, QuestResult::QUEST_RESULT_ACCEPTED, slot);
    refresh_collect(player);  // R10: what the character already carries counts
    if (auto* added = state.find(quest->id)) {
        for (std::size_t i = 0; i < quest->objectives.size(); ++i) {
            ByteBuffer b;
            b.write_u32(quest->id);
            b.write_u8(static_cast<std::uint8_t>(i));
            b.write_u16(added->progress[i]);
            b.write_u16(quest->objectives[i].count);
            world_.send_to(player, {Opcode::SMSG_QUESTUPDATE_PROGRESS, std::move(b)});
        }
        refresh_status(player, *added);
    }
    // Accepted in the very place it asks for: nobody has to leave and come back.
    if (const auto* terrain = world_.services().get<ITerrain>()) {
        const auto here = terrain->place_at(player.position.map_id, player.position.x, player.position.y);
        if (here && !here->key.empty()) credit_place(player, here->key);
    }
    send_areas(player, *quest);
    metrics().increment("quest.accepted");
    log::info("quest.accepted", {{"quest_id", quest->id}, {"char_level", static_cast<int>(player.level)},
                                 {"quest_level", static_cast<int>(quest->level_for(player.level))}, {"log_count", state.log.size()}});
    return QuestResult::QUEST_RESULT_ACCEPTED;
}

QuestResult QuestService::abandon(Player& player, std::uint8_t slot) {
    auto& state = progress(player);
    auto it = std::find_if(state.log.begin(), state.log.end(), [slot](const QuestLogEntry& e) { return e.slot == slot; });
    if (it == state.log.end()) return QuestResult::QUEST_RESULT_UNKNOWN_QUEST;
    const QuestLogEntry entry = *it;
    state.log.erase(it);
    std::uint32_t done = 0, required = 0;
    if (const auto* quest = catalog_.find(entry.quest_id)) {
        // R11: the items given when accepting are destroyed, nothing else is returned.
        if (auto* inventory = world_.services().get<IInventory>()) {
            for (const auto& item : quest->start_items) {
                const auto have = std::min(item.count, inventory->count_item(player, item.item));
                if (have > 0) inventory->remove_item(player, item.item, have);
            }
        }
        for (std::size_t i = 0; i < quest->objectives.size(); ++i) {
            done += entry.progress[i];
            required += quest->objectives[i].count;
        }
    }
    metrics().increment("quest.abandoned");
    log::info("quest.abandoned", {{"quest_id", entry.quest_id}, {"progress_pct", required ? done * 100 / required : 0},
                                  {"age_s", now_s() - entry.accepted_at}});
    send_result(player, entry.quest_id, QuestResult::QUEST_RESULT_ABANDONED, slot);
    return QuestResult::QUEST_RESULT_ABANDONED;
}

QuestResult QuestService::turn_in(Player& player, const Creature& npc, std::uint32_t quest_id, std::uint8_t choice) {
    const auto* quest = catalog_.find(quest_id);
    if (!quest) return QuestResult::QUEST_RESULT_UNKNOWN_QUEST;
    if (quest->ender_npc != npc.entry) return QuestResult::QUEST_RESULT_NOT_ELIGIBLE;
    if (!in_reach(player, npc)) return QuestResult::QUEST_RESULT_TOO_FAR;  // R21
    auto& state = progress(player);
    refresh_collect(player);  // the inventory is the truth for collect objectives
    auto* entry = state.find(quest_id);
    if (!entry) return state.rewarded.contains(quest_id) ? QuestResult::QUEST_RESULT_ALREADY_DONE : QuestResult::QUEST_RESULT_NOT_COMPLETE;
    if (entry->status != QuestState::QUEST_COMPLETE) return QuestResult::QUEST_RESULT_NOT_COMPLETE;
    if (!quest->choice_rewards.empty() && choice >= quest->choice_rewards.size()) return QuestResult::QUEST_RESULT_INVALID_CHOICE;  // R23

    std::vector<LootItem> items;
    for (const auto& item : quest->fixed_rewards) items.push_back({item.item, item.count});
    if (!quest->choice_rewards.empty()) items.push_back({quest->choice_rewards[choice].item, quest->choice_rewards[choice].count});

    // --- validate everything before changing anything (R24, R25) ---
    auto* inventory = world_.services().get<IInventory>();
    if (inventory) {
        std::uint32_t new_stacks = 0;
        for (const auto& item : items) {
            if (!inventory->can_store(player, item.item_id, item.count)) return QuestResult::QUEST_RESULT_INVENTORY_FULL;
            if (inventory->count_item(player, item.item_id) == 0) ++new_stacks;
        }
        if (new_stacks > inventory->free_slots(player)) return QuestResult::QUEST_RESULT_INVENTORY_FULL;
        for (const auto& o : quest->objectives) {
            if (o.type == ObjectiveType::collect && inventory->count_item(player, o.target) < o.count) {
                return QuestResult::QUEST_RESULT_NOT_COMPLETE;
            }
        }
    }

    // --- apply: the quest leaves the log first, so a second packet finds it turned in ---
    const QuestLogEntry done = *entry;
    state.log.erase(std::find_if(state.log.begin(), state.log.end(), [quest_id](const QuestLogEntry& e) { return e.quest_id == quest_id; }));
    const auto now = now_s();
    state.rewarded[quest_id] = now;
    if (quest->repeat == RepeatKind::daily) state.daily[quest_id] = now;
    std::uint32_t cycle = 0;
    if (quest->brecha_task) {
        cycle = done.cycle_id;
        ++state.brecha_completed[cycle];
    }
    if (inventory) {
        for (const auto& o : quest->objectives) {
            if (o.type == ObjectiveType::collect) inventory->remove_item(player, o.target, o.count);  // R14
        }
    }
    std::uint32_t xp = 0;
    if (auto* experience = world_.services().get<IExperience>(); experience && quest->reward_xp > 0) {
        xp = experience->grant_xp(player, scaled_xp(*quest, player.level), XpSource::quest, quest_id);  // R26
    }
    if (auto* money = world_.services().get<IMoney>(); money && quest->reward_money > 0) {
        if (money->modify_money(player, quest->reward_money, MoneyReason::quest)) {
            metrics().increment("money_created_total.quest", quest->reward_money);
        } else {
            log::warn("quest.money_not_granted", {{"quest_id", quest_id}});  // money cap: the rest is still given
        }
    }
    if (!items.empty()) {
        if (auto* loot = world_.services().get<ILoot>()) {
            loot->grant(player, items, 0);
        } else if (inventory) {
            for (const auto& item : items) inventory->add_item(player, item.item_id, item.count);
        }
    }
    for (const auto& rep : quest->rep_rewards) reputation_.change(player, rep.faction_id, rep.value, RepSource::quest);
    if (quest->brecha_task) add_preparation(*quest, player.faction, cycle);

    ByteBuffer b;
    b.write_u32(quest_id);
    b.write_u32(xp);
    b.write_u32(quest->reward_money);
    b.write_u8(static_cast<std::uint8_t>(items.size()));
    for (const auto& item : items) {
        b.write_u32(item.item_id);
        b.write_u32(item.count);
    }
    b.write_u32(quest->next_quest_id);
    world_.send_to(player, {Opcode::SMSG_QUEST_REWARD, std::move(b)});

    metrics().increment("quest.completed");
    log::info("quest.completed", {{"quest_id", quest_id}, {"duration_s", now - done.accepted_at},
                                  {"char_level", static_cast<int>(player.level)}, {"xp", xp}, {"money", quest->reward_money},
                                  {"choice_index", static_cast<int>(choice)}});
    world_.events().publish(QuestCompleted{player.guid(), quest_id});  // 24 saves the character

    // Chains: the next quest is offered straight away if this NPC gives it.
    if (const auto* next = catalog_.find(quest->next_quest_id);
        next && next->starter_npc == npc.entry && can_take(player, *next) == QuestResult::QUEST_RESULT_ACCEPTED) {
        send_details(player, npc, *next);
    }
    return QuestResult::QUEST_RESULT_ACCEPTED;
}

void QuestService::add_preparation(const QuestTemplate& quest, Faction side, std::uint32_t cycle) {
    // R33: diminishing returns towards the cap: each task adds less the more
    // preparation the Breach already has, and never goes past the cap.
    const float cap = settings_.brecha_preparation_cap_pct;
    float& points = preparation_[{cycle, quest.brecha.brecha_id, static_cast<std::uint8_t>(side)}];
    const float before = points;
    points = std::min(cap, before + quest.brecha.preparation * (1.0f - before / cap));
    const bool capped = points >= cap - 0.001f;
    metrics().increment("brecha_tasks_completed");
    log::info("brecha_task.completed", {{"brecha_id", quest.brecha.brecha_id}, {"role", quest.brecha.siege ? "siege" : "defense"},
                                        {"cycle_id", cycle}, {"preparation_added", static_cast<double>(points - before)},
                                        {"capped", capped}});
    const auto value = static_cast<double>(points);
    const auto brecha = quest.brecha.brecha_id;
    const int side_value = static_cast<int>(side);
    world_.characters_db().post(
        [cycle, brecha, side_value, value](db::Database& db) {
            db.prepare("INSERT INTO brecha_preparation (cycle_id, brecha_id, side, points) VALUES (?1, ?2, ?3, ?4)"
                       " ON CONFLICT(cycle_id, brecha_id, side) DO UPDATE SET points = excluded.points")
                .bind(1, cycle)
                .bind(2, brecha)
                .bind(3, side_value)
                .bind(4, value)
                .run();
        },
        [] {});
}

void QuestService::load_preparation() {
    auto rows = std::make_shared<std::vector<std::tuple<std::uint32_t, std::uint32_t, std::uint8_t, float>>>();
    world_.characters_db().post(
        [rows](db::Database& db) {
            auto q = db.prepare("SELECT cycle_id, brecha_id, side, points FROM brecha_preparation");
            while (q.step()) {
                rows->emplace_back(static_cast<std::uint32_t>(q.column_int(0)), static_cast<std::uint32_t>(q.column_int(1)),
                                   static_cast<std::uint8_t>(q.column_int(2)), static_cast<float>(q.column_double(3)));
            }
        },
        [this, rows] {
            for (const auto& [cycle, brecha, side, points] : *rows) preparation_[{cycle, brecha, side}] = points;
        });
}

// ----------------------------------------------------------- progress ---

void QuestService::set_progress(Player& player, QuestLogEntry& entry, std::size_t index, std::uint32_t value) {
    const auto* quest = catalog_.find(entry.quest_id);
    if (!quest || index >= quest->objectives.size() || entry.status == QuestState::QUEST_FAILED) return;
    const auto required = quest->objectives[index].count;
    const auto clamped = static_cast<std::uint16_t>(std::min<std::uint32_t>(value, required));  // never above (R12)
    if (entry.progress[index] == clamped) return;
    entry.progress[index] = clamped;
    ByteBuffer b;
    b.write_u32(entry.quest_id);
    b.write_u8(static_cast<std::uint8_t>(index));
    b.write_u16(clamped);
    b.write_u16(required);
    world_.send_to(player, {Opcode::SMSG_QUESTUPDATE_PROGRESS, std::move(b)});  // R18
    refresh_status(player, entry);
}

void QuestService::refresh_status(Player& player, QuestLogEntry& entry) {
    const auto* quest = catalog_.find(entry.quest_id);
    if (!quest || entry.status == QuestState::QUEST_FAILED) return;
    bool all = true;
    for (std::size_t i = 0; i < quest->objectives.size(); ++i) all = all && entry.progress[i] >= quest->objectives[i].count;
    if (all && entry.status == QuestState::QUEST_INCOMPLETE) {
        entry.status = QuestState::QUEST_COMPLETE;
        ByteBuffer b;
        b.write_u32(entry.quest_id);
        world_.send_to(player, {Opcode::SMSG_QUESTUPDATE_COMPLETE, std::move(b)});
    } else if (!all && entry.status == QuestState::QUEST_COMPLETE) {
        entry.status = QuestState::QUEST_INCOMPLETE;  // sold or destroyed a collected item (R13)
    }
}

void QuestService::refresh_collect(Player& player) {
    auto* inventory = world_.services().get<IInventory>();
    if (!inventory) return;
    auto& state = progress(player);
    for (auto& entry : state.log) {
        const auto* quest = catalog_.find(entry.quest_id);
        if (!quest) continue;
        for (std::size_t i = 0; i < quest->objectives.size(); ++i) {
            if (quest->objectives[i].type == ObjectiveType::collect) {
                set_progress(player, entry, i, inventory->count_item(player, quest->objectives[i].target));
            }
        }
    }
}

void QuestService::credit_kill(Player& player, std::uint32_t entry_id) {
    auto* state = player.get<QuestProgress>();
    if (!state) return;
    for (auto& entry : state->log) {
        const auto* quest = catalog_.find(entry.quest_id);
        if (!quest) continue;
        for (std::size_t i = 0; i < quest->objectives.size(); ++i) {
            const auto& o = quest->objectives[i];
            if (o.type == ObjectiveType::kill && o.target == entry_id) set_progress(player, entry, i, entry.progress[i] + 1u);
        }
    }
}

void QuestService::on_creature_killed(const CreatureKilled& event) {
    // R12: the player with the tag, plus the members of its group within 40 tiles.
    const ObjectGuid credited = event.tapped_by.empty() ? event.killer : event.tapped_by;
    Player* tapper = world_.find_player(credited);
    if (!tapper) return;
    std::vector<Player*> players{tapper};
    if (auto* social = world_.services().get<ISocial>()) {
        const Creature* corpse = world_.find_creature(event.creature);
        const Position where = corpse ? corpse->position : tapper->position;
        if (const auto group = social->group_id(*tapper); group != 0) {
            for (const auto member_guid : social->group_members(group)) {
                Player* member = world_.find_player(member_guid);
                if (!member || member == tapper || member->position.map_id != where.map_id) continue;
                if (centre_distance(member->position, where) <= settings_.group_kill_distance) players.push_back(member);
            }
        }
    }
    for (Player* player : players) credit_kill(*player, event.entry);
}

void QuestService::on_region_discovered(const RegionDiscovered& event) {
    Player* player = world_.find_player(event.player);
    if (!player) return;
    auto* state = player->get<QuestProgress>();
    if (!state) return;
    for (auto& entry : state->log) {
        const auto* quest = catalog_.find(entry.quest_id);
        if (!quest) continue;
        for (std::size_t i = 0; i < quest->objectives.size(); ++i) {
            const auto& o = quest->objectives[i];
            if (o.type == ObjectiveType::explore && o.place.empty() && o.target == event.region_id) set_progress(*player, entry, i, o.count);
        }
    }
}

// Unlike a region, a place counts every time you walk in: the quest may come later.
void QuestService::on_place_entered(const PlaceEntered& event) {
    if (Player* player = world_.find_player(event.player)) credit_place(*player, event.key);
}

void QuestService::credit_place(Player& player, const std::string& key) {
    auto* state = player.get<QuestProgress>();
    if (!state) return;
    for (auto& entry : state->log) {
        const auto* quest = catalog_.find(entry.quest_id);
        if (!quest) continue;
        for (std::size_t i = 0; i < quest->objectives.size(); ++i) {
            const auto& o = quest->objectives[i];
            if (o.type == ObjectiveType::explore && o.place == key) set_progress(player, entry, i, o.count);
        }
    }
}

void QuestService::talk_to(Player& player, const Creature& npc) {
    auto* state = player.get<QuestProgress>();
    if (!state) return;
    for (auto& entry : state->log) {
        const auto* quest = catalog_.find(entry.quest_id);
        if (!quest) continue;
        for (std::size_t i = 0; i < quest->objectives.size(); ++i) {
            const auto& o = quest->objectives[i];
            if (o.type == ObjectiveType::talk && o.target == npc.entry) set_progress(player, entry, i, o.count);
        }
    }
}

void QuestService::check_expiry(Player& player) {
    auto* state = player.get<QuestProgress>();
    if (!state) return;
    const auto now = now_s();
    const auto cycle = brecha_cycle();
    auto fail = [&](std::uint32_t quest_id, QuestFailReason reason) {
        ByteBuffer b;
        b.write_u32(quest_id);
        b.write_u8(static_cast<std::uint8_t>(reason));
        world_.send_to(player, {Opcode::SMSG_QUESTUPDATE_FAILED, std::move(b)});
        metrics().increment("quest.failed");
        log::info("quest.failed", {{"quest_id", quest_id}, {"reason", reason == QuestFailReason::QUEST_FAIL_TIMEOUT ? "timeout" : "cycle_ended"}});
    };
    // R31: Breach tasks of a closed cycle leave the log without reward.
    for (auto it = state->log.begin(); it != state->log.end();) {
        const auto* quest = catalog_.find(it->quest_id);
        if (quest && quest->brecha_task && it->cycle_id != cycle) {
            const auto id = it->quest_id;
            it = state->log.erase(it);
            fail(id, QuestFailReason::QUEST_FAIL_CYCLE_ENDED);
        } else {
            ++it;
        }
    }
    // R19: the time limit runs offline too (expires_at is wall-clock).
    for (auto& entry : state->log) {
        if (entry.expires_at != 0 && now >= entry.expires_at && entry.status != QuestState::QUEST_FAILED) {
            entry.status = QuestState::QUEST_FAILED;
            fail(entry.quest_id, QuestFailReason::QUEST_FAIL_TIMEOUT);
        }
    }
    // Old cycle counters are no longer needed.
    for (auto it = state->brecha_completed.begin(); it != state->brecha_completed.end();) {
        it = it->first != cycle ? state->brecha_completed.erase(it) : std::next(it);
    }
}

void QuestService::update(std::chrono::milliseconds elapsed) {
    if (!validated_against_others_) {  // first tick: every system is installed now (R5)
        validated_against_others_ = true;
        catalog_.validate_against(world_.services().get<ICreatures>(), world_.services().get<IItems>(),
                                  world_.services().get<ITerrain>());
    }
    since_check_ms_ += elapsed.count();
    if (since_check_ms_ < 1000) return;
    since_check_ms_ = 0;
    world_.for_each_player([this](Player& player) { check_expiry(player); });
}

// ------------------------------------------------------- npc and wire ---

const Creature* QuestService::find_npc(const Player& player, std::uint64_t npc_guid) const {
    const Creature* npc = world_.find_creature(ObjectGuid{npc_guid});
    if (!npc || npc->position.map_id != player.position.map_id) return nullptr;
    if (npc->faction != Faction::none && npc->faction != player.faction) return nullptr;  // hostile NPCs do not talk
    if (const auto* creatures = world_.services().get<ICreatures>(); creatures && creatures->is_corpse(npc->guid())) return nullptr;
    if (const auto* death = world_.services().get<IDeath>(); death && death->is_dead(player)) return nullptr;
    return npc;
}

bool QuestService::in_reach(const Player& player, const Creature& npc) const {
    const auto* visibility = world_.services().get<IVisibility>();
    const float distance = visibility ? visibility->distance(player, npc) : centre_distance(player.position, npc.position);
    return distance <= settings_.interact_distance;
}

void QuestService::send_result(Player& player, std::uint32_t quest_id, QuestResult result, std::uint8_t slot) {
    ByteBuffer b;
    b.write_u32(quest_id);
    b.write_u8(static_cast<std::uint8_t>(result));
    b.write_u8(slot);
    world_.send_to(player, {Opcode::SMSG_QUEST_RESULT, std::move(b)});
}

void QuestService::send_quest_list(Player& player, const Creature& npc) {
    struct Item {
        std::uint32_t id;
        const std::string* title;
        QuestGiverStatus status;
    };
    std::vector<Item> list;
    const auto& state = progress(player);
    for (const auto* quest : catalog_.all()) {
        if (!quest->enabled) continue;
        if (quest->ender_npc == npc.entry) {
            if (const auto* entry = state.find(quest->id)) {
                list.push_back({quest->id, &quest->title,
                                entry->status == QuestState::QUEST_COMPLETE ? QuestGiverStatus::QUESTGIVER_REWARD_READY
                                                                            : QuestGiverStatus::QUESTGIVER_INCOMPLETE});
                continue;
            }
        }
        if (quest->starter_npc == npc.entry && can_take(player, *quest, false) == QuestResult::QUEST_RESULT_ACCEPTED) {
            const bool trivial = player.level > quest->level_for(player.level) + kLowLevelGap;
            list.push_back({quest->id, &quest->title,
                            trivial ? QuestGiverStatus::QUESTGIVER_AVAILABLE_LOW_LEVEL : QuestGiverStatus::QUESTGIVER_AVAILABLE});
        }
    }
    ByteBuffer b;
    b.write_u64(npc.guid().raw);
    b.write_string(catalog_.greeting(npc.entry));
    b.write_u8(static_cast<std::uint8_t>(list.size()));
    for (const auto& item : list) {
        b.write_u32(item.id);
        b.write_string(*item.title);
        b.write_u8(static_cast<std::uint8_t>(item.status));
    }
    world_.send_to(player, {Opcode::SMSG_QUESTGIVER_QUEST_LIST, std::move(b)});
}

void QuestService::send_details(Player& player, const Creature& npc, const QuestTemplate& quest) {
    ByteBuffer b;
    b.write_u64(npc.guid().raw);
    b.write_u32(quest.id);
    b.write_u8(quest.level_for(player.level));
    b.write_string(quest.title);
    b.write_string(quest.details);
    b.write_string(quest.objectives_text);
    b.write_u8(static_cast<std::uint8_t>(quest.objectives.size()));
    for (const auto& o : quest.objectives) {
        b.write_u8(static_cast<std::uint8_t>(o.type));
        b.write_u32(o.target);
        b.write_u16(o.count);
        b.write_string(o.text);
    }
    b.write_u32(scaled_xp(quest, player.level));
    b.write_u32(quest.reward_money);
    write_rewards(b, quest);
    world_.send_to(player, {Opcode::SMSG_QUEST_DETAILS, std::move(b)});
}

void QuestService::send_offer_reward(Player& player, const Creature& npc, const QuestTemplate& quest) {
    ByteBuffer b;
    b.write_u64(npc.guid().raw);
    b.write_u32(quest.id);
    b.write_string(quest.completion);
    b.write_u32(scaled_xp(quest, player.level));
    b.write_u32(quest.reward_money);
    write_rewards(b, quest);
    world_.send_to(player, {Opcode::SMSG_QUESTGIVER_OFFER_REWARD, std::move(b)});
}

void QuestService::send_log(Player& player) {
    auto& state = progress(player);
    const auto now = now_s();
    ByteBuffer b;
    b.write_u8(static_cast<std::uint8_t>(settings_.log_size));
    b.write_u8(static_cast<std::uint8_t>(state.log.size()));
    for (const auto& entry : state.log) {
        const auto* quest = catalog_.find(entry.quest_id);
        b.write_u8(entry.slot);
        b.write_u32(entry.quest_id);
        b.write_string(quest ? quest->title : std::string());
        b.write_u8(static_cast<std::uint8_t>(entry.status));
        b.write_u32(entry.expires_at > now ? static_cast<std::uint32_t>(entry.expires_at - now) : 0u);
        for (const auto value : entry.progress) b.write_u16(value);
    }
    world_.send_to(player, {Opcode::SMSG_QUEST_LOG, std::move(b)});
}

void QuestService::register_handlers() {
    auto with_player = [this](auto fn) {
        return [this, fn](Session& session, Packet& packet) {
            if (Player* player = world_.player_of(session)) fn(*player, packet.payload);
        };
    };
    auto& ops = world_.opcodes();
    ops.add(Opcode::CMSG_QUESTGIVER_STATUS_QUERY, SessionState::in_world, with_player([this](Player& p, ByteBuffer& b) {
        const auto guid = b.read_u64();
        if (!guid) return;
        const Creature* npc = find_npc(p, *guid);
        ByteBuffer out;
        out.write_u64(*guid);
        out.write_u8(static_cast<std::uint8_t>(npc ? giver_status(p, npc->entry) : QuestGiverStatus::QUESTGIVER_NONE));
        world_.send_to(p, {Opcode::SMSG_QUESTGIVER_STATUS, std::move(out)});
    }));
    ops.add(Opcode::CMSG_QUESTGIVER_HELLO, SessionState::in_world, with_player([this](Player& p, ByteBuffer& b) {
        const auto guid = b.read_u64();
        if (!guid) return;
        const Creature* npc = find_npc(p, *guid);
        if (!npc || !in_reach(p, *npc)) return;
        talk_to(p, *npc);
        if (catalog_.involves_npc(npc->entry)) send_quest_list(p, *npc);
    }));
    ops.add(Opcode::CMSG_QUESTGIVER_QUERY_QUEST, SessionState::in_world, with_player([this](Player& p, ByteBuffer& b) {
        const auto guid = b.read_u64();
        const auto quest_id = b.read_u32();
        if (!guid || !quest_id) return;
        const Creature* npc = find_npc(p, *guid);
        const auto* quest = catalog_.find(*quest_id);
        if (!npc || !quest || !in_reach(p, *npc)) return;
        if (quest->starter_npc == npc->entry && can_take(p, *quest, false) == QuestResult::QUEST_RESULT_ACCEPTED) {
            send_details(p, *npc, *quest);
        }
    }));
    ops.add(Opcode::CMSG_QUESTGIVER_ACCEPT_QUEST, SessionState::in_world, with_player([this](Player& p, ByteBuffer& b) {
        const auto guid = b.read_u64();
        const auto quest_id = b.read_u32();
        if (!guid || !quest_id) return;
        const Creature* npc = find_npc(p, *guid);
        const auto result = npc ? accept(p, *npc, *quest_id) : QuestResult::QUEST_RESULT_TOO_FAR;
        if (result != QuestResult::QUEST_RESULT_ACCEPTED) send_result(p, *quest_id, result);
    }));
    ops.add(Opcode::CMSG_QUESTGIVER_COMPLETE_QUEST, SessionState::in_world, with_player([this](Player& p, ByteBuffer& b) {
        const auto guid = b.read_u64();
        const auto quest_id = b.read_u32();
        if (!guid || !quest_id) return;
        const Creature* npc = find_npc(p, *guid);
        const auto* quest = catalog_.find(*quest_id);
        if (!npc || !quest || quest->ender_npc != npc->entry || !in_reach(p, *npc)) {
            send_result(p, *quest_id, QuestResult::QUEST_RESULT_TOO_FAR);
            return;
        }
        refresh_collect(p);
        const auto* entry = progress(p).find(*quest_id);
        if (entry && entry->status == QuestState::QUEST_COMPLETE) send_offer_reward(p, *npc, *quest);
        else send_result(p, *quest_id, QuestResult::QUEST_RESULT_NOT_COMPLETE);
    }));
    ops.add(Opcode::CMSG_QUESTGIVER_CHOOSE_REWARD, SessionState::in_world, with_player([this](Player& p, ByteBuffer& b) {
        const auto guid = b.read_u64();
        const auto quest_id = b.read_u32();
        const auto choice = b.read_u8();
        if (!guid || !quest_id || !choice) return;
        const Creature* npc = find_npc(p, *guid);
        const auto result = npc ? turn_in(p, *npc, *quest_id, *choice) : QuestResult::QUEST_RESULT_TOO_FAR;
        if (result != QuestResult::QUEST_RESULT_ACCEPTED) send_result(p, *quest_id, result);
    }));
    ops.add(Opcode::CMSG_QUESTLOG_REMOVE_QUEST, SessionState::in_world, with_player([this](Player& p, ByteBuffer& b) {
        if (const auto slot = b.read_u8()) {
            if (abandon(p, *slot) != QuestResult::QUEST_RESULT_ABANDONED) send_result(p, 0, QuestResult::QUEST_RESULT_UNKNOWN_QUEST, *slot);
        }
    }));
}

void QuestService::subscribe_events() {
    auto& events = world_.events();
    events.subscribe<CreatureKilled>([this](const CreatureKilled& e) { on_creature_killed(e); });
    events.subscribe<RegionDiscovered>([this](const RegionDiscovered& e) { on_region_discovered(e); });
    events.subscribe<PlaceEntered>([this](const PlaceEntered& e) { on_place_entered(e); });
    auto items_changed = [this](ObjectGuid guid) {
        if (Player* player = world_.find_player(guid); player && player->get<QuestProgress>()) refresh_collect(*player);
    };
    events.subscribe<ItemAdded>([items_changed](const ItemAdded& e) { items_changed(e.player); });
    events.subscribe<ItemRemoved>([items_changed](const ItemRemoved& e) { items_changed(e.player); });
    events.subscribe<GossipOptionSelected>([this](const GossipOptionSelected& e) {
        if (e.action != static_cast<std::uint8_t>(GossipAction::GOSSIP_ACTION_QUEST_LIST)) return;
        Player* player = world_.find_player(e.player);
        const Creature* npc = world_.find_creature(e.npc);
        if (!player || !npc) return;  // 08 already checked the reach (its R18)
        talk_to(*player, *npc);
        send_quest_list(*player, *npc);
    });
    events.subscribe<PlayerEnteredWorld>([this](const PlayerEnteredWorld& e) {
        Player* player = world_.find_player(e.player);
        if (!player) return;
        refresh_collect(*player);
        check_expiry(*player);
        send_log(*player);
        for (const auto& entry : progress(*player).log) {
            if (const auto* quest = catalog_.find(entry.quest_id)) send_areas(*player, *quest);
        }
        reputation_.send_list(*player);
    });
}

// -------------------------------------------------------- persistence ---

CharacterPart QuestService::character_part() const {
    CharacterPart part;
    part.name = "s16_quests";
    part.load = [](db::Database& db, ObjectGuid guid) -> CharacterPart::Apply {
        const auto id = static_cast<std::int64_t>(guid.counter());
        QuestProgress loaded;
        auto q = db.prepare("SELECT quest_id, status, accepted_at, expires_at, cycle_id, slot FROM character_quest WHERE character_guid = ?1");
        q.bind(1, id);
        while (q.step()) {
            QuestLogEntry entry;
            entry.quest_id = static_cast<std::uint32_t>(q.column_int(0));
            entry.status = status_from(q.column_text(1));
            entry.accepted_at = q.column_int(2);
            entry.expires_at = q.column_is_null(3) ? 0 : q.column_int(3);
            entry.cycle_id = q.column_is_null(4) ? 0 : static_cast<std::uint32_t>(q.column_int(4));
            entry.slot = static_cast<std::uint8_t>(q.column_int(5));
            loaded.log.push_back(entry);
        }
        auto o = db.prepare("SELECT quest_id, idx, progress FROM character_quest_objective WHERE character_guid = ?1");
        o.bind(1, id);
        while (o.step()) {
            auto* entry = loaded.find(static_cast<std::uint32_t>(o.column_int(0)));
            const auto index = static_cast<std::size_t>(o.column_int(1));
            if (entry && index < kMaxObjectives) entry->progress[index] = static_cast<std::uint16_t>(o.column_int(2));
        }
        auto r = db.prepare("SELECT quest_id, rewarded_at FROM character_quest_rewarded WHERE character_guid = ?1");
        r.bind(1, id);
        while (r.step()) loaded.rewarded[static_cast<std::uint32_t>(r.column_int(0))] = r.column_int(1);
        auto d = db.prepare("SELECT quest_id, completed_at FROM character_quest_daily WHERE character_guid = ?1");
        d.bind(1, id);
        while (d.step()) loaded.daily[static_cast<std::uint32_t>(d.column_int(0))] = d.column_int(1);
        auto c = db.prepare("SELECT cycle_id, completed FROM character_brecha_task_count WHERE character_guid = ?1");
        c.bind(1, id);
        while (c.step()) loaded.brecha_completed[static_cast<std::uint32_t>(c.column_int(0))] = static_cast<std::uint32_t>(c.column_int(1));
        return [loaded](Player& player) {
            auto& state = player.get_or_add<QuestProgress>();
            state.log = loaded.log;
            state.rewarded = loaded.rewarded;
            state.daily = loaded.daily;
            state.brecha_completed = loaded.brecha_completed;
        };
    };
    part.snapshot = [](const Player& player) -> CharacterPart::Write {
        const auto* state = player.get<QuestProgress>();
        if (!state) return {};
        const auto id = static_cast<std::int64_t>(player.guid().counter());
        QuestProgress copy;
        copy.log = state->log;
        copy.rewarded = state->rewarded;
        copy.daily = state->daily;
        copy.brecha_completed = state->brecha_completed;
        return [id, copy](db::Database& db) {
            for (const char* table : {"character_quest", "character_quest_objective", "character_quest_rewarded", "character_quest_daily",
                                      "character_brecha_task_count"}) {
                db.prepare(std::string("DELETE FROM ") + table + " WHERE character_guid = ?1").bind(1, id).run();
            }
            for (const auto& entry : copy.log) {
                auto insert = db.prepare(
                    "INSERT INTO character_quest (character_guid, quest_id, status, accepted_at, expires_at, cycle_id, slot)"
                    " VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7)");
                insert.bind(1, id).bind(2, entry.quest_id).bind(3, status_name(entry.status)).bind(4, entry.accepted_at);
                if (entry.expires_at) insert.bind(5, entry.expires_at);
                else insert.bind_null(5);
                if (entry.cycle_id) insert.bind(6, entry.cycle_id);
                else insert.bind_null(6);
                insert.bind(7, static_cast<int>(entry.slot)).run();
                for (std::size_t i = 0; i < kMaxObjectives; ++i) {
                    if (entry.progress[i] == 0) continue;
                    db.prepare("INSERT INTO character_quest_objective (character_guid, quest_id, idx, progress) VALUES (?1, ?2, ?3, ?4)")
                        .bind(1, id)
                        .bind(2, entry.quest_id)
                        .bind(3, static_cast<int>(i))
                        .bind(4, static_cast<int>(entry.progress[i]))
                        .run();
                }
            }
            for (const auto& [quest_id, at] : copy.rewarded) {
                db.prepare("INSERT INTO character_quest_rewarded (character_guid, quest_id, rewarded_at) VALUES (?1, ?2, ?3)")
                    .bind(1, id).bind(2, quest_id).bind(3, at).run();
            }
            for (const auto& [quest_id, at] : copy.daily) {
                db.prepare("INSERT INTO character_quest_daily (character_guid, quest_id, completed_at) VALUES (?1, ?2, ?3)")
                    .bind(1, id).bind(2, quest_id).bind(3, at).run();
            }
            for (const auto& [cycle, count] : copy.brecha_completed) {
                db.prepare("INSERT INTO character_brecha_task_count (character_guid, cycle_id, completed) VALUES (?1, ?2, ?3)")
                    .bind(1, id).bind(2, cycle).bind(3, count).run();
            }
        };
    };
    part.erase = [](db::Database& db, ObjectGuid guid) {
        const auto id = static_cast<std::int64_t>(guid.counter());
        for (const char* table : {"character_quest", "character_quest_objective", "character_quest_rewarded", "character_quest_daily",
                                  "character_brecha_task_count"}) {
            db.prepare(std::string("DELETE FROM ") + table + " WHERE character_guid = ?1").bind(1, id).run();
        }
    };
    return part;
}

}  // namespace tf::s16
