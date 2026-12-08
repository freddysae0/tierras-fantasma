#include "game/systems/s18_breaches/content.hpp"

#include <stdexcept>

namespace tf::breaches {

using nlohmann::json;

namespace {

EffectKind effect_from_code(const std::string& code) {
    static const std::map<std::string, EffectKind> kinds{
        {"attack_pct", EffectKind::attack_pct},
        {"defense_pct", EffectKind::defense_pct},
        {"enemy_defense_pct", EffectKind::enemy_defense_pct},
        {"flat_defense", EffectKind::flat_defense},
        {"casualty_reduction", EffectKind::casualty_reduction},
        {"xp_bonus", EffectKind::xp_bonus},
        {"attack_per_5_defenders", EffectKind::attack_per_5_defenders},
        {"multi_cycle_debuff", EffectKind::multi_cycle_debuff},
        {"never_falls", EffectKind::never_falls},
    };
    auto it = kinds.find(code);
    if (it == kinds.end()) throw std::runtime_error("unknown effect " + code);
    return it->second;
}

DruidMode mode_from_code(const std::string& code) {
    if (code == "attack") return DruidMode::attack;
    if (code == "defense") return DruidMode::defense;
    return DruidMode::none;
}

Formula parse_formula(const json& j) {
    Formula f;
    f.version = j.at("formula_version").get<std::uint16_t>();
    const json& c = j.at("constants");
    auto& k = f.constants;
    k.power_per_level = c.at("power_per_level");
    k.power_per_item_level = c.at("power_per_item_level");
    k.k_dr_milli = c.at("k_dr_milli");
    k.supply_cap_milli = c.at("supply_cap_milli");
    k.roll_range_milli = c.at("roll_range_milli");
    k.grace_fortification_milli = c.at("grace_fortification_milli");
    k.casualty_base_milli = c.at("casualty_base_milli");
    k.casualty_reduction_cap_milli = c.at("casualty_reduction_cap_milli");
    k.enemy_defense_cap_milli = c.at("enemy_defense_cap_milli");
    k.debuff_cap_milli = c.at("debuff_cap_milli");
    k.mage_bonus_cap_milli = c.at("mage_bonus_cap_milli");
    k.xp_bonus_cap_milli = c.at("xp_bonus_cap_milli");
    k.xp_win_milli = c.at("xp_win_milli");
    k.xp_loss_milli = c.at("xp_loss_milli");
    k.honor_participation = c.at("honor_participation");
    k.honor_win_milli = c.at("honor_win_milli");
    k.honor_flip_milli = c.at("honor_flip_milli");
    for (const json& e : j.at("class_effects")) {
        ClassEffect effect;
        effect.class_id = e.at("class_id");
        effect.kind = effect_from_code(e.at("effect"));
        effect.mode = mode_from_code(e.value("mode", std::string()));
        effect.value_milli = e.at("value_milli");
        effect.duration_cycles = e.value("duration_cycles", 0u);
        f.class_effects.push_back(effect);
    }
    for (const json& e : j.at("race_effects")) {
        f.race_effects.push_back({e.at("race_id").get<std::uint8_t>(), effect_from_code(e.at("effect")),
                                  e.at("value_milli").get<std::int64_t>()});
    }
    return f;
}

std::optional<json> load_file(ContentStore& content, const std::string& name) {
    return content.load("s18_breaches/" + name);
}

}  // namespace

Faction faction_from_code(const std::string& code) {
    if (code == "seal") return Faction::seal;
    if (code == "veil") return Faction::veil;
    return Faction::none;
}

std::optional<Formula> load_formula(ContentStore& content, std::uint16_t version) {
    auto j = load_file(content, "formula_v" + std::to_string(version) + ".json");
    if (!j) return std::nullopt;
    try {
        return parse_formula(*j);
    } catch (const std::exception& e) {
        content.add_error("s18_breaches/formula: " + std::string(e.what()));
        return std::nullopt;
    }
}

std::optional<BreachContent> load_breach_content(ContentStore& content) {
    auto brechas = load_file(content, "brechas.json");
    auto supplies = load_file(content, "supplies.json");
    auto honor = load_file(content, "honor.json");
    auto chronicle = load_file(content, "chronicle.json");
    auto formula = load_formula(content, 1);
    if (!brechas || !supplies || !honor || !chronicle || !formula) return std::nullopt;

    BreachContent out;
    out.formula = *formula;
    try {
        out.estimate_plenty_from = (*brechas)["estimates"].value("plenty_from", 5u);
        out.estimate_many_from = (*brechas)["estimates"].value("many_from", 15u);
        for (const json& c : brechas->at("categories")) {
            CategoryData cat;
            cat.category_id = c.at("category_id");
            cat.name = c.at("name");
            cat.base_fortification = c.at("base_fortification");
            cat.loot_table_win = c.value("loot_table_win", 0u);
            cat.loot_table_loss = c.value("loot_table_loss", 0u);
            out.categories[cat.category_id] = cat;
        }
        for (const json& b : brechas->at("brechas")) {
            BrechaData data;
            data.brecha_id = b.at("brecha_id");
            data.name = b.at("name");
            data.region_id = b.at("region_id");
            data.category_id = b.at("category_id");
            data.initial_owner = faction_from_code(b.at("initial_owner"));
            for (const json& f : b.at("borders")) data.borders.push_back(faction_from_code(f));
            data.adjacent = b.at("adjacent").get<std::vector<std::uint32_t>>();
            if (data.initial_owner == Faction::none || !out.categories.contains(data.category_id)) {
                throw std::runtime_error("brecha " + std::to_string(data.brecha_id) + ": owner or category invalid");
            }
            out.brechas[data.brecha_id] = data;
        }
        for (const json& s : supplies->at("supplies")) {
            SupplyData data;
            data.item_id = s.at("item_id");
            data.group = s.at("group");
            data.faction = faction_from_code(s.value("faction", std::string("any")));
            const std::string side = s.value("side", std::string("any"));
            data.side = side == "attack" ? SupplySide::attack : side == "defense" ? SupplySide::defense : SupplySide::any;
            data.bonus_milli = s.at("bonus_milli");
            out.supplies[data.item_id] = data;
        }
        auto& h = out.honor;
        h.kill_base = honor->at("kill_base");
        h.dr_steps = honor->at("dr_steps").get<std::vector<std::uint32_t>>();
        h.group_range_tiles = honor->at("group_range_tiles");
        h.res_grace_s = honor->at("res_grace_s");
        h.daily_victims_cap = honor->at("daily_victims_cap");
        h.kill_trade_threshold = honor->at("kill_trade_threshold");
        h.dishonor_penalty = honor->at("dishonor_penalty");
        h.civilian_creature_entries = honor->at("civilian_creature_entries").get<std::vector<std::uint32_t>>();
        if (h.dr_steps.empty()) throw std::runtime_error("honor.dr_steps is empty");

        out.chronicle.seal_name = (*chronicle)["factions"].value("seal", std::string("el Sello"));
        out.chronicle.veil_name = (*chronicle)["factions"].value("veil", std::string("el Velo"));
        for (const json& p : chronicle->at("phrases")) {
            out.chronicle.phrases.push_back({p.at("situation"), faction_from_code(p.value("side", std::string("any"))),
                                             p.value("weight", 1u), p.at("text")});
        }
    } catch (const std::exception& e) {
        content.add_error("s18_breaches: " + std::string(e.what()));
        return std::nullopt;
    }
    return out;
}

}  // namespace tf::breaches
