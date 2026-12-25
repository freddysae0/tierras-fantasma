#include "game/systems/s16_quests/quest_templates.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s09_items.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/systems/s16_quests/reputation.hpp"

#include <set>

namespace tf::s16 {

namespace {

using nlohmann::json;

std::vector<ItemReward> parse_items(const json& q, const char* key) {
    std::vector<ItemReward> out;
    for (const auto& i : q.value(key, json::array())) out.push_back({i.at("item").get<std::uint32_t>(), i.value("count", 1u)});
    return out;
}

ObjectiveType parse_objective_type(const std::string& type) {
    if (type == "kill") return ObjectiveType::kill;
    if (type == "collect") return ObjectiveType::collect;
    if (type == "explore") return ObjectiveType::explore;
    if (type == "talk") return ObjectiveType::talk;
    throw std::runtime_error("unknown objective type: " + type);
}

QuestTemplate parse_quest(const json& q) {
    QuestTemplate quest;
    quest.id = q.at("id").get<std::uint32_t>();
    quest.brecha_task = q.value("kind", std::string("normal")) == "brecha_task";
    quest.quest_level = q.value("quest_level", std::int16_t{1});
    quest.min_level = q.value("min_level", std::uint8_t{1});
    quest.allowed_races = q.value("allowed_races", std::vector<std::uint8_t>{});
    quest.allowed_classes = q.value("allowed_classes", std::vector<std::uint8_t>{});
    const auto side = q.value("faction_side", std::string("any"));
    quest.side = side == "seal" ? Faction::seal : side == "veil" ? Faction::veil : Faction::none;
    quest.starter_npc = q.value("starter_npc", 0u);
    quest.ender_npc = q.value("ender_npc", 0u);
    quest.prev_quest_id = q.value("prev_quest_id", 0u);
    quest.next_quest_id = q.value("next_quest_id", 0u);
    quest.exclusive_group = q.value("exclusive_group", 0u);
    if (q.contains("required_rep")) {
        quest.required_rep_faction = q["required_rep"].at("faction_id").get<std::uint32_t>();
        quest.required_rep_min = q["required_rep"].at("min").get<std::int32_t>();
    }
    const auto repeat = q.value("repeat", std::string("none"));
    quest.repeat = repeat == "daily" ? RepeatKind::daily : repeat == "brecha_cycle" ? RepeatKind::brecha_cycle : RepeatKind::none;
    quest.time_limit_s = q.value("time_limit_s", 0u);
    quest.reward_xp = q.value("reward_xp", 0u);
    quest.reward_money = q.value("reward_money", 0u);
    for (const auto& o : q.value("objectives", json::array())) {
        QuestObjective objective;
        objective.type = parse_objective_type(o.at("type").get<std::string>());
        if (objective.type == ObjectiveType::explore) objective.place = o.value("place", std::string());
        objective.target = objective.place.empty() ? o.at("target").get<std::uint32_t>() : 0u;
        objective.count = o.value("count", std::uint16_t{1});
        quest.objectives.push_back(objective);
    }
    quest.fixed_rewards = parse_items(q, "reward_items");
    quest.choice_rewards = parse_items(q, "reward_choice");
    quest.start_items = parse_items(q, "start_items");
    for (const auto& r : q.value("reward_reputation", json::array())) {
        quest.rep_rewards.push_back({r.at("faction_id").get<std::uint32_t>(), r.at("value").get<std::int32_t>()});
    }
    if (q.contains("brecha")) {
        const auto& b = q["brecha"];
        quest.brecha.brecha_id = b.at("brecha_id").get<std::uint32_t>();
        quest.brecha.siege = b.value("role", std::string("defense")) == "siege";
        quest.brecha.preparation = b.value("preparation", 0.0f);
    }
    return quest;
}

}  // namespace

bool QuestCatalog::load(const json& quests, const json* texts, std::string& error) {
    try {
        for (const auto& q : quests.at("quests")) {
            QuestTemplate quest = parse_quest(q);
            if (quest.id == 0 || quests_.contains(quest.id)) {
                error = "duplicate or zero quest id " + std::to_string(quest.id);
                return false;
            }
            quests_[quest.id] = std::move(quest);
        }
        if (texts) {
            const json greetings = texts->value("greetings", json::object());
            for (const auto& [entry, text] : greetings.items()) {
                greetings_[static_cast<std::uint32_t>(std::stoul(entry))] = text.get<std::string>();
            }
            const json all = texts->value("quests", json::object());
            for (auto& [id, quest] : quests_) {
                auto it = all.find(std::to_string(id));
                if (it == all.end()) continue;
                quest.title = it->value("title", std::string());
                quest.details = it->value("details", std::string());
                quest.objectives_text = it->value("objectives", std::string());
                quest.completion = it->value("completion", std::string());
                const auto lines = it->value("objective_texts", std::vector<std::string>{});
                for (std::size_t i = 0; i < quest.objectives.size() && i < lines.size(); ++i) quest.objectives[i].text = lines[i];
            }
        }
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
    return true;
}

void QuestCatalog::disable(QuestTemplate& quest, const std::string& problem) {
    if (!quest.enabled) return;
    quest.enabled = false;
    metrics().increment("quest.template_invalid");
    log::warn("quest.template_invalid", {{"quest_id", quest.id}, {"problem", problem}});
}

void QuestCatalog::validate(const ReputationData& reputation) {
    for (auto& [id, quest] : quests_) {
        if (quest.objectives.empty() || quest.objectives.size() > kMaxObjectives) disable(quest, "objective_count");
        for (const auto& o : quest.objectives) {
            if (o.count == 0 || (o.target == 0 && o.place.empty())) disable(quest, "objective_not_positive");
        }
        if (quest.fixed_rewards.size() > kMaxFixedRewards || quest.choice_rewards.size() > kMaxChoiceRewards ||
            quest.rep_rewards.size() > kMaxRepRewards) {
            disable(quest, "too_many_rewards");
        }
        for (const auto* list : {&quest.fixed_rewards, &quest.choice_rewards, &quest.start_items}) {
            for (const auto& item : *list) {
                if (item.item == 0 || item.count == 0) disable(quest, "reward_not_positive");
            }
        }
        for (const auto& rep : quest.rep_rewards) {
            if (!reputation.faction(rep.faction_id)) disable(quest, "unknown_reputation_faction");
        }
        if (quest.required_rep_faction != 0 && !reputation.faction(quest.required_rep_faction)) {
            disable(quest, "unknown_reputation_faction");
        }
        if (quest.starter_npc == 0 || quest.ender_npc == 0) disable(quest, "missing_npc");
        if (quest.prev_quest_id != 0 && !quests_.contains(quest.prev_quest_id)) disable(quest, "unknown_prev_quest");
        if (quest.next_quest_id != 0 && !quests_.contains(quest.next_quest_id)) disable(quest, "unknown_next_quest");
        if (quest.brecha_task && (quest.repeat != RepeatKind::brecha_cycle || quest.brecha.brecha_id == 0)) {
            disable(quest, "brecha_task_without_cycle");
        }
        // Circular chain: following prev_quest_id must end.
        std::set<std::uint32_t> seen{id};
        for (std::uint32_t prev = quest.prev_quest_id; prev != 0;) {
            if (!seen.insert(prev).second) {
                disable(quest, "circular_chain");
                break;
            }
            auto it = quests_.find(prev);
            prev = it == quests_.end() ? 0 : it->second.prev_quest_id;
        }
    }
}

void QuestCatalog::validate_against(const ICreatures* creatures, const IItems* items, const ITerrain* terrain) {
    for (auto& [id, quest] : quests_) {
        if (creatures) {
            if (!creatures->info(quest.starter_npc) || !creatures->info(quest.ender_npc)) disable(quest, "unknown_npc");
            for (const auto& o : quest.objectives) {
                if ((o.type == ObjectiveType::kill || o.type == ObjectiveType::talk) && !creatures->info(o.target)) {
                    disable(quest, "unknown_creature");
                }
            }
        }
        if (terrain) {
            for (const auto& o : quest.objectives) {
                if (!o.place.empty() && !terrain->place(o.place)) disable(quest, "unknown_place " + o.place);
            }
        }
        if (items) {
            for (const auto& o : quest.objectives) {
                if (o.type == ObjectiveType::collect && !items->info(o.target)) disable(quest, "unknown_item");
            }
            for (const auto* list : {&quest.fixed_rewards, &quest.choice_rewards, &quest.start_items}) {
                for (const auto& item : *list) {
                    if (!items->info(item.item)) disable(quest, "unknown_item");
                }
            }
        }
    }
}

const QuestTemplate* QuestCatalog::find(std::uint32_t id) const {
    auto it = quests_.find(id);
    return it == quests_.end() ? nullptr : &it->second;
}

std::vector<const QuestTemplate*> QuestCatalog::all() const {
    std::vector<const QuestTemplate*> out;
    for (const auto& [id, quest] : quests_) out.push_back(&quest);
    return out;
}

std::string QuestCatalog::greeting(std::uint32_t npc_entry) const {
    auto it = greetings_.find(npc_entry);
    return it == greetings_.end() ? std::string() : it->second;
}

bool QuestCatalog::involves_npc(std::uint32_t npc_entry) const {
    for (const auto& [id, quest] : quests_) {
        if (quest.enabled && (quest.starter_npc == npc_entry || quest.ender_npc == npc_entry)) return true;
    }
    return false;
}

}  // namespace tf::s16
