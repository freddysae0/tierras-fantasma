#include "game/systems/s13_professions/catalog.hpp"

#include <algorithm>

namespace tf::s13 {

namespace {

using nlohmann::json;

std::optional<ProfessionKind> parse_kind(const std::string& text) {
    if (text == "GATHERING") return ProfessionKind::gathering;
    if (text == "CRAFTING") return ProfessionKind::crafting;
    if (text == "SECONDARY") return ProfessionKind::secondary;
    return std::nullopt;
}

std::optional<RecipeSource> parse_source(const std::string& text) {
    if (text == "START") return RecipeSource::start;
    if (text == "TRAINER") return RecipeSource::trainer;
    if (text == "ITEM") return RecipeSource::item;
    return std::nullopt;
}

std::optional<ModifierKind> parse_modifier(const std::string& text) {
    if (text == "CRAFT_SUCCESS_PTS") return ModifierKind::craft_success_pts;
    if (text == "EXTRA_YIELD_PCT") return ModifierKind::extra_yield_pct;
    if (text == "CAST_SPEED_PCT") return ModifierKind::cast_speed_pct;
    return std::nullopt;
}

// Colour thresholds must grow: required <= yellow < green < grey (R9).
bool thresholds_ok(std::uint16_t required, std::uint16_t yellow, std::uint16_t green, std::uint16_t grey) {
    return required <= yellow && yellow < green && green < grey;
}

const json& array_of(const json& doc, const char* key) {
    static const json empty = json::array();
    auto it = doc.find(key);
    return it != doc.end() && it->is_array() ? *it : empty;
}

}  // namespace

std::vector<std::string> Catalog::load(const json& professions, const json& recipes, const json& nodes,
                                       const json& world_points) {
    std::vector<std::string> errors;
    try {
        for (const auto& row : array_of(professions, "professions")) {
            ProfessionInfo p;
            p.id = row.at("profession_id").get<std::uint32_t>();
            p.name_key = row.value("name_key", "");
            const auto kind = parse_kind(row.value("kind", ""));
            if (!kind) errors.push_back("profesión " + std::to_string(p.id) + ": kind desconocido");
            p.kind = kind.value_or(ProfessionKind::crafting);
            p.min_game_version = row.value("min_game_version", std::uint8_t{1});
            p.tool_item = row.value("tool_item", 0u);
            p.speed_item = row.value("speed_item", 0u);
            if (!professions_.emplace(p.id, p).second) errors.push_back("profesión repetida: " + std::to_string(p.id));
        }
        for (const auto& row : array_of(professions, "ranks")) {
            RankInfo r;
            r.rank = row.at("rank").get<std::uint8_t>();
            r.name_key = row.value("name_key", "");
            r.max_skill = row.at("max_skill").get<std::uint16_t>();
            r.min_level_crafting = row.value("min_level_crafting", std::uint8_t{1});
            r.min_level_gathering = row.value("min_level_gathering", std::uint8_t{1});
            r.min_skill_to_learn = row.value("min_skill_to_learn", std::uint16_t{0});
            r.cost = row.value("cost", 0u);
            if (r.rank != ranks_.size() + 1) errors.push_back("los rangos deben ir en orden desde 1");
            if (!ranks_.empty() && r.max_skill <= ranks_.back().max_skill) errors.push_back("el tope de rango debe crecer");
            ranks_.push_back(r);
        }
        if (ranks_.empty()) errors.push_back("no hay rangos de profesión");
        for (const auto& row : array_of(professions, "trainers")) {
            TrainerInfo t;
            t.creature_entry = row.at("creature_entry").get<std::uint32_t>();
            t.profession_id = row.at("profession_id").get<std::uint32_t>();
            t.max_rank = row.value("max_rank", std::uint8_t{4});
            if (!professions_.contains(t.profession_id)) errors.push_back("instructor de una profesión desconocida");
            trainers_.push_back(t);
        }
        for (const auto& row : array_of(professions, "modifiers")) {
            Modifier m;
            m.race_id = row.value("race_id", std::uint8_t{0});
            m.class_id = row.value("class_id", std::uint8_t{0});
            m.profession_id = row.value("profession_id", 0u);
            if (row.contains("profession_kind")) m.kind_filter = parse_kind(row.at("profession_kind").get<std::string>());
            const auto kind = parse_modifier(row.value("kind", ""));
            if (!kind) errors.push_back("modificador de kind desconocido");
            m.kind = kind.value_or(ModifierKind::craft_success_pts);
            m.value = row.at("value").get<std::int32_t>();
            modifiers_.push_back(m);
        }

        for (const auto& row : array_of(recipes, "recipes")) {
            RecipeInfo r;
            r.id = row.at("recipe_id").get<std::uint32_t>();
            const std::string where = "receta " + std::to_string(r.id);
            r.profession_id = row.at("profession_id").get<std::uint32_t>();
            r.name_key = row.value("name_key", "");
            r.level = row.value("level", std::uint8_t{1});
            r.skill_required = row.at("skill_required").get<std::uint16_t>();
            r.skill_yellow = row.at("skill_yellow").get<std::uint16_t>();
            r.skill_green = row.at("skill_green").get<std::uint16_t>();
            r.skill_grey = row.at("skill_grey").get<std::uint16_t>();
            r.result_item = row.at("result_item").get<std::uint32_t>();
            r.result_min = row.value("result_min", 1u);
            r.result_max = row.value("result_max", r.result_min);
            r.cast_ms = row.value("cast_ms", 3000u);
            r.base_success_pct = row.value("base_success_pct", std::uint8_t{75});
            r.tool_item = row.value("tool_item", 0u);
            r.station = row.value("station", "");
            const auto source = parse_source(row.value("learned_from", "START"));
            if (!source) errors.push_back(where + ": learned_from desconocido");
            r.source = source.value_or(RecipeSource::start);
            r.trainer_cost = row.value("trainer_cost", 0u);
            r.min_game_version = row.value("min_game_version", std::uint8_t{1});
            r.battle_supply = row.value("battle_supply", false);
            for (const auto& reagent : array_of(row, "reagents")) {
                r.reagents.push_back({reagent.at("item_id").get<std::uint32_t>(), reagent.at("count").get<std::uint32_t>()});
            }
            if (!professions_.contains(r.profession_id)) errors.push_back(where + ": profesión desconocida");
            if (!thresholds_ok(r.skill_required, r.skill_yellow, r.skill_green, r.skill_grey)) {
                errors.push_back(where + ": umbrales de color fuera de orden");
            }
            if (r.reagents.empty()) errors.push_back(where + ": sin materiales");
            if (r.result_min < 1 || r.result_max < r.result_min) errors.push_back(where + ": result_min/max inválidos");
            if (!recipes_.emplace(r.id, r).second) errors.push_back("receta repetida: " + std::to_string(r.id));
        }

        for (const auto& row : array_of(nodes, "node_types")) {
            NodeTypeInfo n;
            n.id = row.at("node_type").get<std::uint32_t>();
            const std::string where = "nodo " + std::to_string(n.id);
            n.name = row.value("name", "");
            n.profession_id = row.at("profession_id").get<std::uint32_t>();
            n.level = row.value("level", std::uint8_t{1});
            n.required_skill = row.at("required_skill").get<std::uint16_t>();
            n.skill_yellow = row.at("skill_yellow").get<std::uint16_t>();
            n.skill_green = row.at("skill_green").get<std::uint16_t>();
            n.skill_grey = row.at("skill_grey").get<std::uint16_t>();
            n.vigor_cost = row.value("vigor_cost", 1u);
            n.cast_ms = row.value("cast_ms", 3000u);
            n.charges_min = row.value("charges_min", std::uint8_t{1});
            n.charges_max = row.value("charges_max", n.charges_min);
            n.respawn_seconds = row.value("respawn_seconds", 300u);
            for (const auto& loot : array_of(row, "loot")) {
                NodeLoot l;
                l.item_id = loot.at("item_id").get<std::uint32_t>();
                l.min = loot.value("min", 1u);
                l.max = loot.value("max", l.min);
                l.chance_pct = loot.value("chance_pct", std::uint8_t{100});
                n.loot.push_back(l);
            }
            const auto* profession = this->profession(n.profession_id);
            if (!profession || profession->kind == ProfessionKind::crafting) errors.push_back(where + ": profesión de recolección desconocida");
            if (!thresholds_ok(n.required_skill, n.skill_yellow, n.skill_green, n.skill_grey)) {
                errors.push_back(where + ": umbrales de color fuera de orden");
            }
            if (n.loot.empty() || n.loot.front().chance_pct != 100) errors.push_back(where + ": el primer botín debe ser seguro (100 %)");
            if (n.charges_min < 1 || n.charges_max < n.charges_min) errors.push_back(where + ": cargas inválidas");
            if (!node_types_.emplace(n.id, n).second) errors.push_back("nodo repetido: " + std::to_string(n.id));
        }
        const json spawns = nodes.value("spawns", json::object());
        spawns_.seed = spawns.value("seed", std::uint64_t{0});
        for (const auto& map : array_of(spawns, "maps")) spawns_.maps.push_back(map.get<std::uint32_t>());
        spawns_.per_region = spawns.value("per_region", 0u);
        spawns_.region_radius = spawns.value("region_radius", 10.0f);
        for (const auto& row : array_of(spawns, "region_rules")) {
            RegionSpawnRule rule;
            rule.max_region_level = row.at("max_region_level").get<std::uint8_t>();
            rule.node_types = row.at("node_types").get<std::vector<std::uint32_t>>();
            spawns_.region_rules.push_back(rule);
        }
        for (const auto& row : array_of(spawns, "areas")) {
            SpawnArea a;
            a.map_id = row.value("map_id", 0u);
            a.x = row.at("x").get<float>();
            a.y = row.at("y").get<float>();
            a.radius = row.at("radius").get<float>();
            a.count = row.at("count").get<std::uint32_t>();
            a.node_types = row.at("node_types").get<std::vector<std::uint32_t>>();
            spawns_.areas.push_back(a);
        }
        auto check_types = [&](const std::vector<std::uint32_t>& types) {
            for (auto id : types) {
                if (!node_types_.contains(id)) errors.push_back("zona de aparición con un nodo desconocido: " + std::to_string(id));
            }
        };
        for (const auto& rule : spawns_.region_rules) check_types(rule.node_types);
        for (const auto& area : spawns_.areas) check_types(area.node_types);

        for (const auto& row : array_of(world_points, "stations")) {
            stations_.push_back({row.at("station").get<std::string>(), row.value("map_id", 0u), row.at("x").get<float>(),
                                 row.at("y").get<float>()});
        }
        capital_station_radius_ = world_points.value("capital_station_radius", 0.0f);
        for (const auto& s : array_of(world_points, "capital_stations")) capital_stations_.push_back(s.get<std::string>());
    } catch (const std::exception& e) {
        errors.push_back(std::string("datos de profesiones mal formados: ") + e.what());
    }
    return errors;
}

const ProfessionInfo* Catalog::profession(std::uint32_t id) const {
    auto it = professions_.find(id);
    return it == professions_.end() ? nullptr : &it->second;
}

const RankInfo* Catalog::rank(std::uint8_t rank) const {
    return rank >= 1 && rank <= ranks_.size() ? &ranks_[rank - 1] : nullptr;
}

const RecipeInfo* Catalog::recipe(std::uint32_t id) const {
    auto it = recipes_.find(id);
    return it == recipes_.end() ? nullptr : &it->second;
}

const NodeTypeInfo* Catalog::node_type(std::uint32_t id) const {
    auto it = node_types_.find(id);
    return it == node_types_.end() ? nullptr : &it->second;
}

const TrainerInfo* Catalog::trainer(std::uint32_t creature_entry, std::uint32_t profession_id) const {
    auto it = std::find_if(trainers_.begin(), trainers_.end(), [&](const TrainerInfo& t) {
        return t.creature_entry == creature_entry && t.profession_id == profession_id;
    });
    return it == trainers_.end() ? nullptr : &*it;
}

std::int32_t Catalog::modifier(ModifierKind kind, std::uint8_t race_id, std::uint8_t class_id,
                               const ProfessionInfo& profession) const {
    std::int32_t total = 0;
    for (const auto& m : modifiers_) {
        if (m.kind != kind) continue;
        if (m.race_id != 0 && m.race_id != race_id) continue;
        if (m.class_id != 0 && m.class_id != class_id) continue;
        if (m.profession_id != 0 && m.profession_id != profession.id) continue;
        if (m.kind_filter && *m.kind_filter != profession.kind) continue;
        total += m.value;
    }
    return total;
}

}  // namespace tf::s13
