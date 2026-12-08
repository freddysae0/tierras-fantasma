#include "game/systems/s02_characters/character_data.hpp"

namespace tf::characters {

namespace {

template <class T>
T number(const nlohmann::json& object, const char* key, std::vector<std::string>& errors, const std::string& where) {
    if (!object.contains(key) || !object[key].is_number()) {
        errors.push_back(where + ": missing number '" + key + "'");
        return T{};
    }
    return object[key].get<T>();
}

}  // namespace

void CharacterData::load(const nlohmann::json& characters, const nlohmann::json& start_positions,
                         const nlohmann::json& names, std::vector<std::string>& errors) {
    const std::string file = "characters.json";
    for (const auto& r : characters.value("races", nlohmann::json::array())) {
        RaceData race;
        race.race_id = number<std::uint8_t>(r, "race_id", errors, file);
        race.code = r.value("code", "");
        const int faction = number<int>(r, "faction", errors, file);
        if (faction != 1 && faction != 2) errors.push_back(file + ": race " + race.code + " has no valid faction");
        race.faction = static_cast<Faction>(faction);
        race.enabled = r.value("enabled", true);
        const auto& appearance = r.value("appearance", nlohmann::json::object());
        for (std::size_t slot = 0; slot < kAppearanceSlots; ++slot) {
            race.options[slot] = number<std::uint8_t>(appearance, kAppearanceSlotNames[slot], errors,
                                                      file + " race " + race.code + " appearance");
            if (race.options[slot] == 0) errors.push_back(file + ": race " + race.code + " has no " + kAppearanceSlotNames[slot]);
        }
        races_[race.race_id] = race;
    }
    for (const auto& c : characters.value("classes", nlohmann::json::array())) {
        ClassData klass;
        klass.class_id = number<std::uint8_t>(c, "class_id", errors, file);
        klass.code = c.value("code", "");
        klass.enabled = c.value("enabled", true);
        classes_[klass.class_id] = klass;
    }
    for (const auto& a : characters.value("race_class_allowed", nlohmann::json::array())) {
        const auto race_id = number<std::uint8_t>(a, "race_id", errors, file);
        const auto class_id = number<std::uint8_t>(a, "class_id", errors, file);
        if (!races_.contains(race_id) || !classes_.contains(class_id)) {
            errors.push_back(file + ": race_class_allowed points to an unknown race or class");
            continue;
        }
        allowed_.insert({race_id, class_id});
    }
    if (races_.empty() || classes_.empty()) errors.push_back(file + ": no races or classes");

    const std::string starts_file = "s02_characters/start_positions.json";
    for (const auto& s : start_positions.value("start_positions", nlohmann::json::array())) {
        const auto race_id = number<std::uint8_t>(s, "race_id", errors, starts_file);
        StartPosition start;
        start.position.map_id = number<std::uint32_t>(s, "map_id", errors, starts_file);
        start.position.x = number<float>(s, "x", errors, starts_file);
        start.position.y = number<float>(s, "y", errors, starts_file);
        const auto facing = number<int>(s, "facing", errors, starts_file);
        if (facing < 0 || facing > 3) errors.push_back(starts_file + ": facing must be 0-3");
        start.position.facing = static_cast<Facing>(facing);
        start.zone_id = number<std::uint32_t>(s, "zone_id", errors, starts_file);
        start.intro_text_id = number<std::uint32_t>(s, "intro_text_id", errors, starts_file);
        starts_[race_id] = start;
    }
    for (const auto& [race_id, race] : races_) {
        if (!starts_.contains(race_id)) errors.push_back(starts_file + ": no start position for race " + race.code);
    }

    for (const auto& reserved : names.value("reserved", nlohmann::json::array())) {
        name_filter_.reserved.push_back(name_key(reserved.get<std::string>()));
    }
    for (const auto& word : names.value("filter", nlohmann::json::array())) {
        const std::string match = word.value("match", "contains");
        if (match != "contains" && match != "exact") errors.push_back("s02_characters/names.json: match must be exact or contains");
        name_filter_.words.push_back({name_key(word.value("pattern", "")), match == "contains"});
    }
}

const RaceData* CharacterData::race(std::uint8_t race_id) const {
    auto it = races_.find(race_id);
    return it == races_.end() ? nullptr : &it->second;
}

const ClassData* CharacterData::class_data(std::uint8_t class_id) const {
    auto it = classes_.find(class_id);
    return it == classes_.end() ? nullptr : &it->second;
}

bool CharacterData::allowed(std::uint8_t race_id, std::uint8_t class_id) const {
    return allowed_.contains({race_id, class_id});
}

const StartPosition* CharacterData::start(std::uint8_t race_id) const {
    auto it = starts_.find(race_id);
    return it == starts_.end() ? nullptr : &it->second;
}

}  // namespace tf::characters
