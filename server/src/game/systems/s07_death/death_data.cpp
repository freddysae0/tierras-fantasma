#include "game/systems/s07_death/death_data.hpp"

namespace tf::death {

namespace {

std::optional<Faction> parse_faction(const std::string& text) {
    if (text == "none") return Faction::none;
    if (text == "seal") return Faction::seal;
    if (text == "veil") return Faction::veil;
    return std::nullopt;
}

}  // namespace

std::optional<DeathConfig> parse_config(const nlohmann::json& json, std::string& error) {
    try {
        DeathConfig c;
        c.auto_release_ms = json.at("auto_release_ms").get<std::uint32_t>();
        c.ghost_speed_mult = json.at("ghost_speed_mult").get<float>();
        c.reclaim_radius = json.at("reclaim_radius").get<float>();
        c.reclaim_health_pct = json.at("reclaim_health_pct").get<std::uint32_t>();
        c.reclaim_mana_pct = json.at("reclaim_mana_pct").get<std::uint32_t>();
        c.durability_loss_death_pct = json.at("durability_loss_death_pct").get<std::uint32_t>();
        c.durability_loss_guardian_pct = json.at("durability_loss_guardian_pct").get<std::uint32_t>();
        c.weakness_min_level = json.at("weakness_min_level").get<std::uint32_t>();
        c.weakness_minutes_per_level = json.at("weakness_minutes_per_level").get<std::uint32_t>();
        c.weakness_max_minutes = json.at("weakness_max_minutes").get<std::uint32_t>();
        c.weakness_stat_pct = json.at("weakness_stat_pct").get<std::uint32_t>();
        c.weakness_spell_id = json.at("weakness_spell_id").get<std::uint32_t>();
        c.pvp_reclaim_delays_ms = json.at("pvp_reclaim_delays_ms").get<std::vector<std::uint32_t>>();
        c.pvp_death_window_ms = json.at("pvp_death_window_ms").get<std::uint32_t>();
        c.resurrect_request_ttl_ms = json.at("resurrect_request_ttl_ms").get<std::uint32_t>();
        c.return_breath_ms = json.at("return_breath_ms").get<std::uint32_t>();
        c.repop_min_interval_ms = json.at("repop_min_interval_ms").get<std::uint32_t>();
        c.spirit_healer_range = json.at("spirit_healer_range").get<float>();
        c.spirit_healer_entry = json.at("spirit_healer_entry").get<std::uint32_t>();
        c.spawn_spirit_healers = json.at("spawn_spirit_healers").get<bool>();
        if (c.pvp_reclaim_delays_ms.empty() || c.weakness_stat_pct > 100) {
            error = "pvp_reclaim_delays_ms vacío o weakness_stat_pct > 100";
            return std::nullopt;
        }
        return c;
    } catch (const std::exception& e) {
        error = e.what();
        return std::nullopt;
    }
}

std::optional<std::vector<Graveyard>> parse_graveyards(const nlohmann::json& json, std::string& error) {
    try {
        std::vector<Graveyard> out;
        for (const auto& item : json.at("graveyards")) {
            Graveyard g;
            g.id = item.at("id").get<std::uint32_t>();
            g.name = item.at("name").get<std::string>();
            g.position.map_id = item.at("map_id").get<std::uint32_t>();
            g.position.x = item.at("x").get<float>();
            g.position.y = item.at("y").get<float>();
            const auto faction = parse_faction(item.at("faction").get<std::string>());
            if (!faction) {
                error = "cementerio " + std::to_string(g.id) + ": facción desconocida";
                return std::nullopt;
            }
            g.faction = *faction;
            out.push_back(std::move(g));
        }
        return out;
    } catch (const std::exception& e) {
        error = e.what();
        return std::nullopt;
    }
}

}  // namespace tf::death
