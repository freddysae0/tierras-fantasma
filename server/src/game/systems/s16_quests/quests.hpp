// The quest engine of system 16 (docs/sistemas/16-misiones-y-reputacion.md).
//
// The WoW flow: an NPC offers the quests the character may take (R6), the
// player accepts them into a log of 20 (R9), server events move the
// objectives forward (kills, items, regions, talking to an NPC: R12-R18), and
// the NPC that ends the quest gives the rewards in one step (R21-R27).
// Daily quests repeat after the daily reset; Breach tasks (R28-R33) are
// limited per 6-hour cycle and add a capped preparation to their Breach.
#pragma once

#include "common/config.hpp"
#include "common/opcodes.hpp"
#include "game/core/character_store.hpp"
#include "game/core/contracts/s16_quests.hpp"
#include "game/core/entity.hpp"
#include "game/systems/s16_quests/quest_templates.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <map>
#include <tuple>
#include <vector>

namespace tf {
class World;
struct CreatureKilled;
struct PlaceEntered;
struct RegionDiscovered;
}  // namespace tf

namespace tf::s16 {

class ReputationService;

struct QuestSettings {
    std::size_t log_size = 20;               // R9 (Quests.LogSize)
    float interact_distance = 3.0f;          // tiles, R8 and R21
    float group_kill_distance = 40.0f;       // tiles, R12
    std::uint32_t brecha_tasks_per_cycle = 2;  // R30
    float brecha_preparation_cap_pct = 10.0f;  // R33
    std::int64_t brecha_cycle_offset_s = 3600;  // UTC offset of the battle hours (Madrid in winter)
    std::int64_t daily_reset_hour_utc = 4;
    static QuestSettings from(const Config& config);
};

// One quest in the character's log.
struct QuestLogEntry {
    std::uint32_t quest_id = 0;
    std::uint8_t slot = 0;
    QuestState status = QuestState::QUEST_INCOMPLETE;
    std::int64_t accepted_at = 0;
    std::int64_t expires_at = 0;  // 0 = no time limit
    std::uint32_t cycle_id = 0;   // Breach tasks: the cycle they belong to
    std::array<std::uint16_t, kMaxObjectives> progress{};
};

// The character's quest state (component).
struct QuestProgress : Component {
    std::vector<QuestLogEntry> log;
    std::map<std::uint32_t, std::int64_t> rewarded;           // quest -> when (R27, chains)
    std::map<std::uint32_t, std::int64_t> daily;              // daily quest -> last turn-in
    std::map<std::uint32_t, std::uint32_t> brecha_completed;  // cycle -> tasks turned in (R30)

    QuestLogEntry* find(std::uint32_t quest_id);
    const QuestLogEntry* find(std::uint32_t quest_id) const;
};

class QuestService final : public IQuests {
public:
    QuestService(World& world, QuestCatalog catalog, ReputationService& reputation, QuestSettings settings);

    // --- IQuests ---
    // True once the quest has been turned in (rewarded) at least once.
    bool is_quest_complete(const Player& player, std::uint32_t quest_id) const override;
    bool has_quest(const Player& player, std::uint32_t quest_id) const override;
    std::uint32_t brecha_cycle() const override;
    float brecha_preparation_pct(std::uint32_t cycle, std::uint32_t brecha_id, Faction side) const override;

    void register_handlers();
    void subscribe_events();
    void update(std::chrono::milliseconds elapsed);
    void load_preparation();
    CharacterPart character_part() const;

    // --- the rules, public for the tests ---
    std::int64_t now_s() const;  // wall clock: unix time at install + game time
    QuestProgress& progress(Player& player) { return player.get_or_add<QuestProgress>(); }
    const QuestCatalog& catalog() const { return catalog_; }
    // R6 (+R9 and R30 when accepting). QUEST_RESULT_ACCEPTED = may take it.
    QuestResult can_take(const Player& player, const QuestTemplate& quest, bool check_log = true) const;
    QuestGiverStatus giver_status(Player& player, std::uint32_t npc_entry);
    QuestResult accept(Player& player, const Creature& npc, std::uint32_t quest_id);
    QuestResult abandon(Player& player, std::uint8_t slot);
    QuestResult turn_in(Player& player, const Creature& npc, std::uint32_t quest_id, std::uint8_t choice);
    std::uint32_t scaled_xp(const QuestTemplate& quest, std::uint8_t player_level) const;  // R26

private:
    const Creature* find_npc(const Player& player, std::uint64_t npc_guid) const;
    bool in_reach(const Player& player, const Creature& npc) const;
    void talk_to(Player& player, const Creature& npc);
    void send_quest_list(Player& player, const Creature& npc);
    void send_details(Player& player, const Creature& npc, const QuestTemplate& quest);
    void send_offer_reward(Player& player, const Creature& npc, const QuestTemplate& quest);
    void send_result(Player& player, std::uint32_t quest_id, QuestResult result, std::uint8_t slot = 0);
    void send_log(Player& player);
    void send_areas(Player& player, const QuestTemplate& quest);  // quest_areas.cpp
    std::vector<const QuestTemplate*> ways_to_get(Player& player, std::uint32_t item);

    void set_progress(Player& player, QuestLogEntry& entry, std::size_t index, std::uint32_t value);
    void refresh_status(Player& player, QuestLogEntry& entry);
    void refresh_collect(Player& player);
    void check_expiry(Player& player);
    void on_creature_killed(const CreatureKilled& event);
    void credit_kill(Player& player, std::uint32_t entry);
    void on_region_discovered(const RegionDiscovered& event);
    void on_place_entered(const PlaceEntered& event);
    void credit_place(Player& player, const std::string& key);
    bool daily_done_today(const QuestProgress& state, std::uint32_t quest_id) const;
    std::uint32_t brecha_tasks_used(const QuestProgress& state) const;
    void add_preparation(const QuestTemplate& quest, Faction side, std::uint32_t cycle);

    World& world_;
    QuestCatalog catalog_;
    ReputationService& reputation_;
    QuestSettings settings_;
    std::int64_t base_unix_ = 0;
    std::uint64_t base_ms_ = 0;
    bool validated_against_others_ = false;
    std::int64_t since_check_ms_ = 0;
    std::map<std::tuple<std::uint32_t, std::uint32_t, std::uint8_t>, float> preparation_;  // (cycle, brecha, side)
};

}  // namespace tf::s16
