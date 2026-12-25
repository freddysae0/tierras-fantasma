// Quest templates as data (docs/sistemas/16, R1 and R5): the quest_template,
// quest_objective, quest_reward_* and creature_queststarter/ender tables of
// the WoW emulators, read from server/data/s16_quests/quests.json and the
// texts from texts.es-ES.json.
#pragma once

#include "game/core/entity.hpp"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace tf {
class ICreatures;
class IItems;
class ITerrain;
}  // namespace tf

namespace tf::s16 {

struct ReputationData;

// Same order as the QuestObjectiveType enum of the protocol.
enum class ObjectiveType : std::uint8_t { kill = 0, collect = 1, explore = 2, talk = 3 };
enum class RepeatKind : std::uint8_t { none, daily, brecha_cycle };

constexpr std::size_t kMaxObjectives = 4;   // decision 2 of the spec
constexpr std::size_t kMaxFixedRewards = 4;   // R22
constexpr std::size_t kMaxChoiceRewards = 6;  // R22
constexpr std::size_t kMaxRepRewards = 3;     // R22

struct QuestObjective {
    ObjectiveType type = ObjectiveType::kill;
    std::uint32_t target = 0;  // creature entry, item id, region id or NPC entry
    std::string place;         // explore: key of a named place ("poi_20_mirador_nao") instead of a region
    std::uint16_t count = 1;
    std::string text;
};

struct ItemReward {
    std::uint32_t item = 0;
    std::uint32_t count = 1;
};

struct RepReward {
    std::uint32_t faction_id = 0;
    std::int32_t value = 0;
};

struct BrechaTask {
    std::uint32_t brecha_id = 0;
    bool siege = false;        // role: defense (false) or siege (true)
    float preparation = 0.0f;  // percentage points before diminishing returns (R33)
};

struct QuestTemplate {
    std::uint32_t id = 0;
    bool brecha_task = false;     // kind brecha_task
    std::int16_t quest_level = 1; // -1 = the character's level
    std::uint8_t min_level = 1;
    std::vector<std::uint8_t> allowed_races;    // empty = all
    std::vector<std::uint8_t> allowed_classes;  // empty = all
    Faction side = Faction::none;               // none = any
    std::uint32_t starter_npc = 0, ender_npc = 0;
    std::uint32_t prev_quest_id = 0, next_quest_id = 0, exclusive_group = 0;
    std::uint32_t required_rep_faction = 0;
    std::int32_t required_rep_min = 0;
    RepeatKind repeat = RepeatKind::none;
    std::uint32_t time_limit_s = 0;
    std::uint32_t reward_xp = 0, reward_money = 0;
    std::vector<QuestObjective> objectives;
    std::vector<ItemReward> fixed_rewards, choice_rewards, start_items;
    std::vector<RepReward> rep_rewards;
    BrechaTask brecha;
    std::string title, details, objectives_text, completion;
    bool enabled = true;  // false after a failed validation (R5)

    std::uint8_t level_for(std::uint8_t player_level) const {
        return quest_level < 0 ? player_level : static_cast<std::uint8_t>(quest_level);
    }
};

class QuestCatalog {
public:
    // Parses the templates and their texts. False only for malformed JSON;
    // templates with wrong content are disabled by validate().
    bool load(const nlohmann::json& quests, const nlohmann::json* texts, std::string& error);

    // R5 inside the data: objective and reward counts, chains that exist and
    // are not circular, known reputation factions. Logs quest.template_invalid.
    void validate(const ReputationData& reputation);
    // R5 against the other systems (first tick: everything is installed):
    // NPCs and creatures in 08, items in 09, places in 22. Null services are skipped.
    void validate_against(const ICreatures* creatures, const IItems* items, const ITerrain* terrain = nullptr);

    const QuestTemplate* find(std::uint32_t id) const;  // enabled or not
    std::vector<const QuestTemplate*> all() const;
    std::string greeting(std::uint32_t npc_entry) const;
    bool involves_npc(std::uint32_t npc_entry) const;  // starts or ends some enabled quest

private:
    void disable(QuestTemplate& quest, const std::string& problem);

    std::map<std::uint32_t, QuestTemplate> quests_;
    std::map<std::uint32_t, std::string> greetings_;
};

}  // namespace tf::s16
