// Content of system 20, read once from server/data/s20_progression/:
// achievements with their criteria, titles and seasons.
//
// The criteria are indexed by (type, target): an event only looks at the
// criteria of its type and target, plus those with target 0 ("any"), never at
// every achievement (R8). Like Achievement_Criteria.dbc grouped by type in
// the WoW emulators.
#pragma once

#include "common/opcodes.hpp"
#include "game/core/entity.hpp"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace tf::s20 {

enum class CriteriaType : std::uint8_t {
    // Counted: every event adds to the counter.
    kill_creature,
    complete_quest,
    discover_region,
    craft_item,
    gather_count,
    battle_participate,
    battle_win,
    brecha_flip,
    honorable_kills,
    deaths,
    event_participate,  // world events (v0.2): accepted in data, nothing feeds it yet
    // Value: the counter keeps the highest value seen.
    reach_level,
    profession_skill,
    reputation_tier,
    achievement_points,
};

std::optional<CriteriaType> parse_criteria_type(const std::string& name);
// reach_level, profession_skill, reputation_tier, achievement_points.
bool is_value_criteria(CriteriaType type);

struct Criteria {
    std::uint32_t id = 0;
    std::uint32_t achievement_id = 0;
    CriteriaType type = CriteriaType::kill_creature;
    std::uint32_t target_id = 0;  // 0 = any
    std::uint32_t count = 1;      // times, or minimum value
    std::string description;
};

struct Achievement {
    std::uint32_t id = 0;
    std::uint32_t category_id = 0;
    std::string name;
    std::string description;
    std::uint16_t points = 0;
    Faction faction = Faction::none;  // none = any
    bool hidden = false;
    bool announce = false;
    bool is_first = false;  // realm first (R9)
    std::uint32_t reward_title_id = 0;
    std::uint32_t reward_item_template = 0;
    std::uint8_t criteria_required = 0;  // 0 = all
    std::vector<std::uint32_t> criteria_ids;
};

struct Title {
    std::uint32_t id = 0;
    std::string text_male;
    std::string text_female;
    bool prefix = true;
    std::string source;
};

struct SeasonReward {
    LeaderboardBoard board = LeaderboardBoard::BOARD_SEASON_HONOR;
    std::uint32_t rank_from = 1;
    std::uint32_t rank_to = 1;
    std::uint32_t reward_title_id = 0;
    std::uint32_t reward_item_template = 0;
};

struct Season {
    std::uint32_t id = 0;
    std::string name;
    std::int64_t starts_at = 0;  // unix seconds, UTC
    std::int64_t ends_at = 0;
    std::vector<SeasonReward> rewards;
};

inline constexpr std::size_t kBoardCount = 4;
// The statistic each board ranks (in character_season_stat).
StatisticId board_stat(LeaderboardBoard board);
std::optional<LeaderboardBoard> parse_board(const std::string& name);

// "2027-01-26T00:00:00Z" -> unix seconds.
std::optional<std::int64_t> parse_utc(const std::string& text);

class Catalog {
public:
    Catalog() = default;
    Catalog(const Catalog&) = delete;  // the index points into the maps
    Catalog& operator=(const Catalog&) = delete;
    Catalog(Catalog&&) = default;
    Catalog& operator=(Catalog&&) = default;

    // Returns one error per problem; empty = valid.
    std::vector<std::string> load(const nlohmann::json& achievements, const nlohmann::json& titles,
                                  const nlohmann::json& seasons);

    const Achievement* achievement(std::uint32_t id) const;
    const Criteria* criteria(std::uint32_t id) const;
    const Title* title(std::uint32_t id) const;
    const std::map<std::uint32_t, Achievement>& achievements() const { return achievements_; }
    const std::map<std::uint32_t, Criteria>& all_criteria() const { return criteria_; }

    // Criteria of exactly this type and target (target 0 = the "any" ones).
    const std::vector<const Criteria*>& criteria_for(CriteriaType type, std::uint32_t target) const;
    const std::vector<const Criteria*>& criteria_of_type(CriteriaType type) const;

    // The season running at `unix_now`, or nullptr between seasons.
    const Season* season_at(std::int64_t unix_now) const;
    const Season* season(std::uint32_t id) const;
    const std::vector<Season>& seasons() const { return seasons_; }

private:
    static std::uint64_t key(CriteriaType type, std::uint32_t target) {
        return (static_cast<std::uint64_t>(type) << 32) | target;
    }

    std::map<std::uint32_t, Achievement> achievements_;
    std::map<std::uint32_t, Criteria> criteria_;
    std::map<std::uint32_t, Title> titles_;
    std::vector<Season> seasons_;
    std::unordered_map<std::uint64_t, std::vector<const Criteria*>> by_type_target_;
    std::unordered_map<std::uint8_t, std::vector<const Criteria*>> by_type_;
};

}  // namespace tf::s20
