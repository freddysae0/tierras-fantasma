// Data of system 07 (docs/sistemas/07-muerte-y-resurreccion.md): the
// constants of world.death_config (R18) and the graveyards, both loaded from
// server/data/s07_death/, plus the per-player DeathComponent.
#pragma once

#include "common/opcodes.hpp"
#include "game/core/contracts/s07_death.hpp"
#include "game/core/entity.hpp"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace tf::death {

struct DeathConfig {
    std::uint32_t auto_release_ms = 360'000;
    float ghost_speed_mult = 1.25f;
    float reclaim_radius = 3.0f;
    std::uint32_t reclaim_health_pct = 50;
    std::uint32_t reclaim_mana_pct = 50;
    std::uint32_t durability_loss_death_pct = 10;
    std::uint32_t durability_loss_guardian_pct = 25;
    std::uint32_t weakness_min_level = 11;
    std::uint32_t weakness_minutes_per_level = 1;
    std::uint32_t weakness_max_minutes = 10;
    std::uint32_t weakness_stat_pct = 75;
    std::uint32_t weakness_spell_id = 0;  // 0 = no ISpells aura, only the component
    std::vector<std::uint32_t> pvp_reclaim_delays_ms{0, 30'000, 60'000};
    std::uint32_t pvp_death_window_ms = 600'000;
    std::uint32_t resurrect_request_ttl_ms = 60'000;
    std::uint32_t return_breath_ms = 5'000;
    std::uint32_t repop_min_interval_ms = 1'000;
    float spirit_healer_range = 5.0f;
    std::uint32_t spirit_healer_entry = 7001;  // creature template of the plañidera (08)
    bool spawn_spirit_healers = true;          // 07 places one at each graveyard if 08 is installed
};

struct Graveyard {
    std::uint32_t id = 0;
    std::string name;
    Position position;
    Faction faction = Faction::none;  // none = neutral (the zone owner decides, if 17 is installed)
};

// Both return nullopt and fill `error` if the JSON is not valid.
std::optional<DeathConfig> parse_config(const nlohmann::json& json, std::string& error);
std::optional<std::vector<Graveyard>> parse_graveyards(const nlohmann::json& json, std::string& error);

// Pending resurrection offered by another player's spell (R12-R13).
struct ResurrectOffer {
    ObjectGuid caster;
    std::string caster_name;
    std::uint32_t spell_id = 0;
    std::uint64_t expires_at_ms = 0;
    float health_fraction = 0.5f;
    float mana_fraction = 0.5f;
    Position caster_position;  // fallback if the corpse is not walkable
};

// Everything 07 keeps per player. Times in game-clock milliseconds (World::now_ms).
struct DeathComponent : Component {
    IDeath::State state = IDeath::State::alive;
    Position corpse;
    KillerType killer_type = KillerType::KILLER_CREATURE;
    std::int64_t died_at_unix = 0;            // wall clock: offline time counts for auto release
    std::uint64_t auto_release_at_ms = 0;
    std::uint64_t reclaim_not_before_ms = 0;  // PvP reclaim delay (R8)
    std::uint32_t pvp_deaths_in_window = 0;
    std::uint64_t pvp_window_ends_ms = 0;
    std::optional<std::uint64_t> last_repop_ms;
    std::optional<ResurrectOffer> offer;
    std::uint64_t weakness_remaining_ms = 0;  // Debilidad del retorno, ticks only while online (R10)
    std::uint64_t breath_ends_ms = 0;         // Aliento del retorno (R16)
    bool release_on_enter = false;            // loaded as a corpse dead for longer than auto_release_ms
};

}  // namespace tf::death
