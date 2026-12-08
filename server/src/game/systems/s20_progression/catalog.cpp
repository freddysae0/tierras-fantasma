#include "game/systems/s20_progression/catalog.hpp"

#include <array>
#include <charconv>
#include <utility>

namespace tf::s20 {

namespace {

constexpr std::array<std::pair<const char*, CriteriaType>, 15> kCriteriaNames = {{
    {"kill_creature", CriteriaType::kill_creature},
    {"complete_quest", CriteriaType::complete_quest},
    {"discover_region", CriteriaType::discover_region},
    {"craft_item", CriteriaType::craft_item},
    {"gather_count", CriteriaType::gather_count},
    {"battle_participate", CriteriaType::battle_participate},
    {"battle_win", CriteriaType::battle_win},
    {"brecha_flip", CriteriaType::brecha_flip},
    {"honorable_kills", CriteriaType::honorable_kills},
    {"deaths", CriteriaType::deaths},
    {"event_participate", CriteriaType::event_participate},
    {"reach_level", CriteriaType::reach_level},
    {"profession_skill", CriteriaType::profession_skill},
    {"reputation_tier", CriteriaType::reputation_tier},
    {"achievement_points", CriteriaType::achievement_points},
}};

const std::vector<const Criteria*> kNoCriteria;

// Howard Hinnant's days_from_civil: days since 1970-01-01 of a proleptic Gregorian date.
std::int64_t days_from_civil(std::int64_t y, unsigned m, unsigned d) {
    y -= m <= 2;
    const std::int64_t era = (y >= 0 ? y : y - 399) / 400;
    const auto yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? static_cast<unsigned>(-3) : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<std::int64_t>(doe) - 719468;
}

std::uint32_t u32(const nlohmann::json& record, const char* key, std::uint32_t fallback = 0) {
    const auto it = record.find(key);
    return it != record.end() && it->is_number_unsigned() ? it->get<std::uint32_t>() : fallback;
}

std::string text(const nlohmann::json& record, const char* key) {
    const auto it = record.find(key);
    return it != record.end() && it->is_string() ? it->get<std::string>() : std::string();
}

bool flag(const nlohmann::json& record, const char* key) {
    const auto it = record.find(key);
    return it != record.end() && it->is_boolean() && it->get<bool>();
}

const nlohmann::json& array_of(const nlohmann::json& file, const char* key) {
    static const nlohmann::json empty = nlohmann::json::array();
    const auto it = file.find(key);
    return it != file.end() && it->is_array() ? *it : empty;
}

}  // namespace

std::optional<CriteriaType> parse_criteria_type(const std::string& name) {
    for (const auto& [text_name, type] : kCriteriaNames) {
        if (name == text_name) return type;
    }
    return std::nullopt;
}

bool is_value_criteria(CriteriaType type) {
    return type == CriteriaType::reach_level || type == CriteriaType::profession_skill ||
           type == CriteriaType::reputation_tier || type == CriteriaType::achievement_points;
}

StatisticId board_stat(LeaderboardBoard board) {
    switch (board) {
        case LeaderboardBoard::BOARD_SEASON_HONOR: return StatisticId::STAT_HONOR_EARNED;
        case LeaderboardBoard::BOARD_BATTLES_WON: return StatisticId::STAT_BATTLES_WON;
        case LeaderboardBoard::BOARD_ACHIEVEMENT_POINTS: return StatisticId::STAT_ACHIEVEMENT_POINTS;
        case LeaderboardBoard::BOARD_REGIONS_DISCOVERED: return StatisticId::STAT_REGIONS_DISCOVERED;
    }
    return StatisticId::STAT_HONOR_EARNED;
}

std::optional<LeaderboardBoard> parse_board(const std::string& name) {
    if (name == "season_honor") return LeaderboardBoard::BOARD_SEASON_HONOR;
    if (name == "battles_won") return LeaderboardBoard::BOARD_BATTLES_WON;
    if (name == "achievement_points") return LeaderboardBoard::BOARD_ACHIEVEMENT_POINTS;
    if (name == "regions_discovered") return LeaderboardBoard::BOARD_REGIONS_DISCOVERED;
    return std::nullopt;
}

std::optional<std::int64_t> parse_utc(const std::string& value) {
    // Exactly "YYYY-MM-DDTHH:MM:SSZ".
    if (value.size() != 20 || value[4] != '-' || value[7] != '-' || value[10] != 'T' || value[13] != ':' ||
        value[16] != ':' || value[19] != 'Z') {
        return std::nullopt;
    }
    auto number = [&](std::size_t at, std::size_t length) -> std::optional<int> {
        int out = 0;
        const char* first = value.data() + at;
        const auto [end, ec] = std::from_chars(first, first + length, out);
        if (ec != std::errc() || end != first + length) return std::nullopt;
        return out;
    };
    const auto y = number(0, 4), mo = number(5, 2), d = number(8, 2), h = number(11, 2), mi = number(14, 2), s = number(17, 2);
    if (!y || !mo || !d || !h || !mi || !s) return std::nullopt;
    if (*mo < 1 || *mo > 12 || *d < 1 || *d > 31 || *h > 23 || *mi > 59 || *s > 59) return std::nullopt;
    return days_from_civil(*y, static_cast<unsigned>(*mo), static_cast<unsigned>(*d)) * 86400 + *h * 3600 + *mi * 60 + *s;
}

std::vector<std::string> Catalog::load(const nlohmann::json& achievements, const nlohmann::json& titles,
                                       const nlohmann::json& seasons) {
    std::vector<std::string> errors;
    auto fail = [&](const std::string& where, const std::string& what) { errors.push_back(where + ": " + what); };

    for (const auto& t : array_of(titles, "titles")) {
        Title title;
        title.id = u32(t, "id");
        title.text_male = text(t, "text_male");
        title.text_female = text(t, "text_female");
        title.prefix = text(t, "position") != "suffix";
        title.source = text(t, "source");
        const std::string where = "titles.json (id " + std::to_string(title.id) + ")";
        if (title.id == 0 || title.text_male.empty() || title.text_female.empty()) fail(where, "id, text_male y text_female son obligatorios");
        const std::string position = text(t, "position");
        if (position != "prefix" && position != "suffix") fail(where, "position debe ser prefix o suffix");
        if (!titles_.emplace(title.id, title).second) fail(where, "id repetido");
    }

    for (const auto& a : array_of(achievements, "achievements")) {
        Achievement ach;
        ach.id = u32(a, "id");
        ach.category_id = u32(a, "category_id");
        ach.name = text(a, "name");
        ach.description = text(a, "description");
        ach.points = static_cast<std::uint16_t>(u32(a, "points"));
        ach.hidden = flag(a, "hidden");
        ach.announce = flag(a, "announce");
        ach.is_first = flag(a, "is_first");
        ach.reward_title_id = u32(a, "reward_title_id");
        ach.reward_item_template = u32(a, "reward_item_template");
        ach.criteria_required = static_cast<std::uint8_t>(u32(a, "criteria_required"));
        const std::string where = "achievements.json (id " + std::to_string(ach.id) + ")";
        const std::string side = a.contains("faction_side") ? text(a, "faction_side") : "any";
        if (side == "seal") ach.faction = Faction::seal;
        else if (side == "veil") ach.faction = Faction::veil;
        else if (side != "any") fail(where, "faction_side debe ser any, seal o veil");
        if (ach.id == 0 || ach.name.empty()) fail(where, "id y name son obligatorios");
        if (ach.reward_title_id != 0 && !titles_.contains(ach.reward_title_id)) fail(where, "reward_title_id no existe");

        for (const auto& c : array_of(a, "criteria")) {
            Criteria cr;
            cr.id = u32(c, "id");
            cr.achievement_id = ach.id;
            cr.target_id = u32(c, "target_id");
            cr.count = u32(c, "count", 1);
            cr.description = text(c, "description");
            const auto type = parse_criteria_type(text(c, "type"));
            const std::string cwhere = where + ", criterio " + std::to_string(cr.id);
            if (!type) {
                fail(cwhere, "tipo desconocido: " + text(c, "type"));
                continue;
            }
            cr.type = *type;
            if (cr.id == 0 || cr.count == 0) fail(cwhere, "id y count deben ser mayores que 0");
            if (!criteria_.emplace(cr.id, cr).second) fail(cwhere, "id de criterio repetido");
            ach.criteria_ids.push_back(cr.id);
        }
        if (ach.criteria_ids.empty()) fail(where, "un logro necesita al menos un criterio");
        if (ach.criteria_required > ach.criteria_ids.size()) fail(where, "criteria_required es mayor que el número de criterios");
        if (!achievements_.emplace(ach.id, ach).second) fail(where, "id repetido");
    }

    for (const auto& s : array_of(seasons, "seasons")) {
        Season season;
        season.id = u32(s, "season_id");
        season.name = text(s, "name");
        const std::string where = "seasons.json (season_id " + std::to_string(season.id) + ")";
        const auto starts = parse_utc(text(s, "starts_at"));
        const auto ends = parse_utc(text(s, "ends_at"));
        if (season.id == 0 || !starts || !ends || *ends <= *starts) {
            fail(where, "season_id, starts_at y ends_at (UTC, ends_at > starts_at) son obligatorios");
            continue;
        }
        season.starts_at = *starts;
        season.ends_at = *ends;
        for (const auto& r : array_of(s, "rewards")) {
            SeasonReward reward;
            const auto board = parse_board(text(r, "board"));
            if (!board) fail(where, "board desconocido: " + text(r, "board"));
            reward.board = board.value_or(LeaderboardBoard::BOARD_SEASON_HONOR);
            reward.rank_from = u32(r, "rank_from", 1);
            reward.rank_to = u32(r, "rank_to", reward.rank_from);
            reward.reward_title_id = u32(r, "reward_title_id");
            reward.reward_item_template = u32(r, "reward_item_template");
            if (reward.rank_from == 0 || reward.rank_to < reward.rank_from) fail(where, "rank_from/rank_to inválidos");
            if (reward.reward_title_id != 0 && !titles_.contains(reward.reward_title_id)) fail(where, "reward_title_id no existe");
            season.rewards.push_back(reward);
        }
        for (const auto& other : seasons_) {
            if (other.id == season.id) fail(where, "season_id repetido");
            if (season.starts_at < other.ends_at && other.starts_at < season.ends_at) fail(where, "se solapa con otra temporada");
        }
        seasons_.push_back(std::move(season));
    }

    for (const auto& [id, cr] : criteria_) {
        by_type_target_[key(cr.type, cr.target_id)].push_back(&cr);
        by_type_[static_cast<std::uint8_t>(cr.type)].push_back(&cr);
    }
    return errors;
}

const Achievement* Catalog::achievement(std::uint32_t id) const {
    const auto it = achievements_.find(id);
    return it == achievements_.end() ? nullptr : &it->second;
}

const Criteria* Catalog::criteria(std::uint32_t id) const {
    const auto it = criteria_.find(id);
    return it == criteria_.end() ? nullptr : &it->second;
}

const Title* Catalog::title(std::uint32_t id) const {
    const auto it = titles_.find(id);
    return it == titles_.end() ? nullptr : &it->second;
}

const std::vector<const Criteria*>& Catalog::criteria_for(CriteriaType type, std::uint32_t target) const {
    const auto it = by_type_target_.find(key(type, target));
    return it == by_type_target_.end() ? kNoCriteria : it->second;
}

const std::vector<const Criteria*>& Catalog::criteria_of_type(CriteriaType type) const {
    const auto it = by_type_.find(static_cast<std::uint8_t>(type));
    return it == by_type_.end() ? kNoCriteria : it->second;
}

const Season* Catalog::season_at(std::int64_t unix_now) const {
    for (const auto& s : seasons_) {
        if (s.starts_at <= unix_now && unix_now < s.ends_at) return &s;
    }
    return nullptr;
}

const Season* Catalog::season(std::uint32_t id) const {
    for (const auto& s : seasons_) {
        if (s.id == id) return &s;
    }
    return nullptr;
}

}  // namespace tf::s20
