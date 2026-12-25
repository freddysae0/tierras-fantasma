#include "game/systems/s07_death/death_service.hpp"

#include "common/db/database.hpp"
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s06_spells.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s09_items.hpp"
#include "game/core/contracts/s17_zones.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/core/contracts/s24_persistence.hpp"
#include "game/core/contracts/s25_dungeons.hpp"
#include "game/core/game_events.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <cmath>
#include <limits>
#include <set>

namespace tf::death {

namespace {

constexpr float kEpsilon = 1e-4f;  // so "3.0 tiles" is inside a 3.0 radius despite float rounding

float centre_distance(const Position& a, const Position& b) { return std::hypot(a.x - b.x, a.y - b.y); }

std::uint32_t remaining_ms(std::uint64_t until, std::uint64_t now) {
    return until > now ? static_cast<std::uint32_t>(std::min<std::uint64_t>(until - now, 0xFFFF'FFFFu)) : 0u;
}

KillerType killer_type_of(ObjectGuid killer) {
    switch (killer.type()) {
        case GuidType::player: return KillerType::KILLER_PLAYER;
        case GuidType::creature: return KillerType::KILLER_CREATURE;
        default: return KillerType::KILLER_ENVIRONMENT;
    }
}

const char* source_name(ResurrectSource source) {
    switch (source) {
        case ResurrectSource::RESURRECT_CORPSE: return "CORPSE";
        case ResurrectSource::RESURRECT_SPIRIT_HEALER: return "GUARDIAN";
        case ResurrectSource::RESURRECT_SPELL: return "SPELL";
    }
    return "UNKNOWN";
}

}  // namespace

const char* killer_type_name(KillerType type) {
    switch (type) {
        case KillerType::KILLER_CREATURE: return "CREATURE";
        case KillerType::KILLER_PLAYER: return "PLAYER";
        case KillerType::KILLER_ENVIRONMENT: return "ENVIRONMENT";
    }
    return "UNKNOWN";
}

DeathService::DeathService(World& world, DeathConfig config, std::vector<Graveyard> graveyards)
    : world_(world), config_(std::move(config)), graveyards_(std::move(graveyards)) {}

// ------------------------------------------------------------- queries ---

IDeath::State DeathService::death_state(const Player& player) const {
    const auto* death = player.get<DeathComponent>();
    return death ? death->state : State::alive;
}

bool DeathService::is_ghost(const Player& player) const { return death_state(player) == State::ghost; }

std::optional<Position> DeathService::corpse_position(const Player& player) const {
    const auto* death = player.get<DeathComponent>();
    if (!death || death->state == State::alive) return std::nullopt;
    return death->corpse;
}

float DeathService::movement_speed_multiplier(const Player& player) const {
    return is_ghost(player) ? config_.ghost_speed_mult : 1.0f;
}

float DeathService::primary_stat_multiplier(const Player& player) const {
    const auto* death = player.get<DeathComponent>();
    if (!death || death->weakness_remaining_ms == 0) return 1.0f;
    return static_cast<float>(100 - config_.weakness_stat_pct) / 100.0f;
}

float DeathService::damage_done_multiplier(const Player& player) const { return primary_stat_multiplier(player); }

bool DeathService::is_protected_from_players(const Player& player) const {
    const auto* death = player.get<DeathComponent>();
    return death && death->state == State::alive && death->breath_ends_ms > world_.now_ms();
}

void DeathService::break_return_breath(Player& player) {
    if (auto* death = player.get<DeathComponent>()) death->breath_ends_ms = 0;
}

// --------------------------------------------------------------- death ---

// R1-R2, R8: the player becomes a corpse where it fell.
void DeathService::kill_player(Player& player, ObjectGuid killer) {
    auto& death = player.get_or_add<DeathComponent>();
    if (death.state != State::alive) return;  // already dead: a second killing blow changes nothing

    const auto now = world_.now_ms();
    const auto type = killer_type_of(killer);
    death.state = State::corpse;
    death.corpse = player.position;
    death.killer_type = type;
    death.died_at_unix = db::unix_now();
    death.auto_release_at_ms = now + config_.auto_release_ms;
    death.last_repop_ms.reset();
    death.offer.reset();
    death.breath_ends_ms = 0;

    // R8: growing reclaim delay for PvP deaths inside the window; creatures do not count.
    death.reclaim_not_before_ms = now;
    if (type == KillerType::KILLER_PLAYER) {
        if (death.pvp_deaths_in_window == 0 || now >= death.pvp_window_ends_ms) {
            death.pvp_deaths_in_window = 0;
            death.pvp_window_ends_ms = now + config_.pvp_death_window_ms;
        }
        ++death.pvp_deaths_in_window;
        const auto index = std::min<std::size_t>(death.pvp_deaths_in_window, config_.pvp_reclaim_delays_ms.size()) - 1;
        const auto delay = config_.pvp_reclaim_delays_ms[index];
        death.reclaim_not_before_ms = now + delay;
        log::info("death.pvp_reclaim_delay", {{"character_id", player.guid().counter()},
                                              {"deaths_in_window", death.pvp_deaths_in_window},
                                              {"delay_ms", delay}});
    }

    if (auto* stats = world_.services().get<IUnitStats>()) {
        if (stats->health(player) > 0) stats->set_health(player, 0);
    }
    if (auto* combat = world_.services().get<ICombat>()) combat->stop_combat(player);
    if (auto* spells = world_.services().get<ISpells>()) spells->remove_auras_on_death(player);

    // R2: 09 knows the items; it applies -10 % unless the killer is a player.
    std::uint8_t durability_lost = 0;
    if (auto* items = world_.services().get<IItems>()) {
        items->apply_death_durability_loss(player, killer);
        if (type != KillerType::KILLER_PLAYER) durability_lost = static_cast<std::uint8_t>(config_.durability_loss_death_pct);
    }

    ByteBuffer died;
    died.write_u64(killer.raw);
    died.write_u8(static_cast<std::uint8_t>(type));
    died.write_u8(durability_lost);
    died.write_u32(config_.auto_release_ms);
    world_.send_to(player, {Opcode::SMSG_PLAYER_DIED, std::move(died)});
    if (auto* visibility = world_.services().get<IVisibility>()) {
        ByteBuffer unit_died;
        unit_died.write_u64(player.guid().raw);
        unit_died.write_u64(killer.raw);
        visibility->send_to_nearby(player, {Opcode::SMSG_UNIT_DIED, std::move(unit_died)}, false);
    }

    metrics().increment("deaths_total");
    metrics().increment(std::string("deaths_total.") + killer_type_name(type));
    log::info("player.death", {{"character_id", player.guid().counter()},
                               {"character_level", static_cast<int>(player.level)},
                               {"class", static_cast<int>(player.class_id)},
                               {"killer_type", killer_type_name(type)},
                               {"durability_lost_pct", static_cast<int>(durability_lost)}});
    world_.events().publish(PlayerDied{player.guid(), killer});
    if (auto* persistence = world_.services().get<IPersistence>()) persistence->request_save(player);
}

// ------------------------------------------------------- release (R4-R5) ---

std::optional<Position> DeathService::graveyard_for(const Player& player, const Position& from) const {
    if (auto* terrain = world_.services().get<ITerrain>()) {
        if (auto poi = terrain->nearest_poi(from.map_id, PoiKind::graveyard, from.x, from.y, player.faction)) {
            return Position{poi->map_id, poi->x, poi->y, Facing::south};
        }
    }
    const Graveyard* best = nullptr;
    float best_distance = std::numeric_limits<float>::max();
    for (const auto& graveyard : graveyards_) {
        if (graveyard.position.map_id != from.map_id) continue;
        const Faction faction = graveyard_faction(graveyard);
        if (faction != Faction::none && faction != player.faction) continue;  // never an enemy graveyard
        const float d = centre_distance(graveyard.position, from);
        if (d < best_distance) {
            best = &graveyard;
            best_distance = d;
        }
    }
    if (!best) return std::nullopt;
    return best->position;
}

// A neutral graveyard in the data file belongs to whoever owns its zone (17).
Faction DeathService::graveyard_faction(const Graveyard& graveyard) const {
    if (graveyard.faction != Faction::none) return graveyard.faction;
    if (auto* zones = world_.services().get<IZones>()) {
        if (const ZoneInfo* zone = zones->zone_at(graveyard.position)) return zone->owner;
    }
    return Faction::none;
}

void DeathService::handle_repop(Player& player) {
    auto* death = player.get<DeathComponent>();
    const auto now = world_.now_ms();
    if (death && death->last_repop_ms && now - *death->last_repop_ms < config_.repop_min_interval_ms) {
        send_failure(player, DeathActionError::DEATH_ERR_RATE_LIMITED);
        return;
    }
    if (death) death->last_repop_ms = now;
    if (!death || death->state != State::corpse) {
        send_failure(player, DeathActionError::DEATH_ERR_NOT_CORPSE);
        return;
    }
    release_spirit(player, *death);
}

bool DeathService::return_in_dungeon(Player& player, DeathComponent& death) {
    const auto* dungeons = is_instance_map(death.corpse.map_id) ? world_.services().get<IDungeons>() : nullptr;
    if (!dungeons) return false;
    auto at = dungeons->respawn_for(player);
    if (!at) at = dungeons->exit_for(player);
    if (!at) return false;
    revive(player, death, *at, config_.reclaim_health_pct / 100.0f, config_.reclaim_mana_pct / 100.0f,
           ResurrectSource::RESURRECT_CORPSE);
    return true;
}

void DeathService::release_spirit(Player& player, DeathComponent& death) {
    death.release_on_enter = false;
    if (return_in_dungeon(player, death)) return;
    const auto graveyard = graveyard_for(player, death.corpse);
    if (!graveyard) {
        log::warn("death.no_graveyard", {{"character_id", player.guid().counter()}, {"map_id", death.corpse.map_id}});
    }
    death.state = State::ghost;  // before moving: the living at the graveyard never see it arrive
    move_to(player, graveyard.value_or(death.corpse));
    if (auto* visibility = world_.services().get<IVisibility>()) visibility->refresh(player);

    ByteBuffer release;
    release.write_u32(player.position.map_id);
    release.write_f32(player.position.x);
    release.write_f32(player.position.y);
    world_.send_to(player, {Opcode::SMSG_DEATH_RELEASE_LOC, std::move(release)});
    send_corpse_location(player, death);
    log::info("player.released", {{"character_id", player.guid().counter()}});
    if (auto* persistence = world_.services().get<IPersistence>()) persistence->request_save(player);
}

// ------------------------------------------------------ reclaim (R7-R8) ---

void DeathService::handle_reclaim_corpse(Player& player) {
    auto* death = player.get<DeathComponent>();
    if (!death || death->state != State::ghost) {
        send_failure(player, DeathActionError::DEATH_ERR_NOT_GHOST);
        return;
    }
    // Server positions only: the client's idea of where it is does not matter.
    if (player.position.map_id != death->corpse.map_id ||
        centre_distance(player.position, death->corpse) > config_.reclaim_radius + kEpsilon) {
        send_failure(player, DeathActionError::DEATH_ERR_TOO_FAR);
        return;
    }
    const auto now = world_.now_ms();
    if (now < death->reclaim_not_before_ms) {
        send_failure(player, DeathActionError::DEATH_ERR_RECLAIM_DELAY, remaining_ms(death->reclaim_not_before_ms, now));
        return;
    }
    // The ghost may choose where to stand within the radius, if it is walkable.
    const Position at = walkable(player.position) ? player.position : death->corpse;
    revive(player, *death, at, config_.reclaim_health_pct / 100.0f, config_.reclaim_mana_pct / 100.0f,
           ResurrectSource::RESURRECT_CORPSE);
}

// ----------------------------------------------------- spirit healer (R9) ---

bool DeathService::is_spirit_healer(const Creature& creature) const {
    if (auto* creatures = world_.services().get<ICreatures>()) {
        return creatures->has_npc_flag(creature, NpcFlag::spirit_healer);
    }
    return creature.entry == config_.spirit_healer_entry;
}

void DeathService::handle_spirit_healer(Player& player, ObjectGuid npc) {
    auto* death = player.get<DeathComponent>();
    if (!death || death->state != State::ghost) {
        send_failure(player, DeathActionError::DEATH_ERR_NOT_GHOST);
        return;
    }
    Creature* healer = world_.find_creature(npc);
    bool valid = healer && is_spirit_healer(*healer) && healer->position.map_id == player.position.map_id;
    if (valid) {
        if (auto* stats = world_.services().get<IUnitStats>()) valid = stats->is_alive(*healer);
    }
    if (!valid) {
        send_failure(player, DeathActionError::DEATH_ERR_NO_SPIRIT_HEALER);
        return;
    }
    auto* visibility = world_.services().get<IVisibility>();
    const float distance = visibility ? visibility->distance(player, *healer) : centre_distance(player.position, healer->position);
    if (distance > config_.spirit_healer_range + kEpsilon) {
        send_failure(player, DeathActionError::DEATH_ERR_TOO_FAR);
        return;
    }

    if (auto* items = world_.services().get<IItems>()) items->apply_spirit_healer_durability_loss(player);
    // R9: min(10, level - 10) minutes from level 11.
    if (player.level >= config_.weakness_min_level) {
        const std::uint64_t minutes = std::min<std::uint64_t>(
            config_.weakness_max_minutes,
            static_cast<std::uint64_t>(player.level - (config_.weakness_min_level - 1)) * config_.weakness_minutes_per_level);
        set_weakness(player, *death, minutes * 60'000);
    }
    metrics().increment("spirit_healer_resurrections_total");
    revive(player, *death, player.position, config_.reclaim_health_pct / 100.0f, config_.reclaim_mana_pct / 100.0f,
           ResurrectSource::RESURRECT_SPIRIT_HEALER);
}

void DeathService::set_weakness(Player& player, DeathComponent& death, std::uint64_t duration_ms) {
    death.weakness_remaining_ms = duration_ms;
    if (config_.weakness_spell_id == 0) return;
    if (auto* spells = world_.services().get<ISpells>()) {
        spells->apply_aura(player, config_.weakness_spell_id, player.guid(), static_cast<std::uint32_t>(duration_ms));
    }
}

// ------------------------------------------- resurrection by spell (R11-R13) ---

bool DeathService::request_resurrect(Player& target, const Player& caster, std::uint32_t spell_id,
                                     float health_fraction, float mana_fraction) {
    auto* death = target.get<DeathComponent>();
    if (!death || death->state == State::alive) return false;
    if (is_dead(caster)) return false;  // the dead cannot cast
    if (caster.faction != target.faction) return false;  // R11: allies only

    death->offer = ResurrectOffer{caster.guid(), caster.name, spell_id,
                                  world_.now_ms() + config_.resurrect_request_ttl_ms,
                                  health_fraction, mana_fraction, caster.position};
    ByteBuffer request;
    request.write_u64(caster.guid().raw);
    request.write_string(caster.name);
    request.write_u32(spell_id);
    request.write_u32(config_.resurrect_request_ttl_ms);
    world_.send_to(target, {Opcode::SMSG_RESURRECT_REQUEST, std::move(request)});
    return true;
}

void DeathService::handle_resurrect_response(Player& player, ObjectGuid caster, bool accept) {
    auto* death = player.get<DeathComponent>();
    if (!death || death->state == State::alive) {
        send_failure(player, DeathActionError::DEATH_ERR_NOT_DEAD);
        return;
    }
    if (!death->offer || death->offer->caster != caster) {
        send_failure(player, DeathActionError::DEATH_ERR_NO_REQUEST);
        return;
    }
    if (world_.now_ms() > death->offer->expires_at_ms) {
        death->offer.reset();
        send_failure(player, DeathActionError::DEATH_ERR_REQUEST_EXPIRED);
        return;
    }
    const ResurrectOffer offer = *death->offer;
    death->offer.reset();
    if (!accept) return;  // R12: declining changes nothing (the caster already paid)
    const Position at = walkable(death->corpse) ? death->corpse : offer.caster_position;
    revive(player, *death, at, offer.health_fraction, offer.mana_fraction, ResurrectSource::RESURRECT_SPELL);
}

// GM or any server-side resurrection: where the corpse lies, no penalty.
void DeathService::resurrect(Player& player, float health_fraction) {
    auto* death = player.get<DeathComponent>();
    if (!death || death->state == State::alive) return;
    const Position at = walkable(death->corpse) ? death->corpse : player.position;
    revive(player, *death, at, health_fraction, health_fraction, ResurrectSource::RESURRECT_SPELL);
}

// ---------------------------------------------------------- common parts ---

void DeathService::revive(Player& player, DeathComponent& death, const Position& at, float health_fraction,
                          float mana_fraction, ResurrectSource source) {
    death.state = State::alive;
    death.offer.reset();
    death.release_on_enter = false;
    death.breath_ends_ms = world_.now_ms() + config_.return_breath_ms;  // R16

    std::uint32_t health = 0, power = 0;
    if (auto* stats = world_.services().get<IUnitStats>()) {
        const auto max_health = stats->max_health(player);
        stats->set_health(player, std::max<std::uint32_t>(1, static_cast<std::uint32_t>(max_health * health_fraction)));
        // Rage, energy and focus follow 03's rules on PlayerResurrected; mana is ours.
        if (stats->power_type(player) == PowerType::mana) {
            const auto target = static_cast<std::int64_t>(stats->max_power(player) * mana_fraction);
            stats->modify_power(player, static_cast<std::int32_t>(target - static_cast<std::int64_t>(stats->power(player))));
        }
    }
    // With its health back, or whoever sees it appear would see a corpse.
    move_to(player, at);
    // The living see it again, and it stops seeing ghosts.
    if (auto* visibility = world_.services().get<IVisibility>()) visibility->refresh(player);
    world_.events().publish(PlayerResurrected{player.guid()});
    if (auto* stats = world_.services().get<IUnitStats>()) {
        health = stats->health(player);
        power = stats->power(player);
    }

    ByteBuffer packet;
    packet.write_u32(player.position.map_id);
    packet.write_f32(player.position.x);
    packet.write_f32(player.position.y);
    packet.write_u32(health);
    packet.write_u32(power);
    packet.write_u8(static_cast<std::uint8_t>(source));
    world_.send_to(player, {Opcode::SMSG_RESURRECTED, std::move(packet)});

    metrics().increment(std::string("resurrections_total.") + source_name(source));
    log::info("player.resurrected", {{"character_id", player.guid().counter()},
                                     {"source", source_name(source)},
                                     {"seconds_dead", db::unix_now() - death.died_at_unix}});
    if (auto* persistence = world_.services().get<IPersistence>()) persistence->request_save(player);
}

void DeathService::move_to(Player& player, const Position& destination) {
    Position to = destination;
    to.facing = player.position.facing;
    if (to.map_id == player.position.map_id && to.x == player.position.x && to.y == player.position.y) return;
    if (auto* visibility = world_.services().get<IVisibility>()) {
        visibility->relocate(player, to);
    } else {
        player.position = to;
    }
}

bool DeathService::walkable(const Position& position) const {
    auto* terrain = world_.services().get<ITerrain>();
    return !terrain || terrain->is_walkable(position.map_id, position.x, position.y);
}

void DeathService::send_failure(const Player& player, DeathActionError error, std::uint32_t wait_ms) {
    ByteBuffer payload;
    payload.write_u8(static_cast<std::uint8_t>(error));
    payload.write_u32(wait_ms);
    world_.send_to(player, {Opcode::SMSG_DEATH_ACTION_FAILED, std::move(payload)});
}

void DeathService::send_corpse_location(const Player& player, const DeathComponent& death) {
    ByteBuffer payload;
    payload.write_u32(death.corpse.map_id);
    payload.write_f32(death.corpse.x);
    payload.write_f32(death.corpse.y);
    payload.write_u32(remaining_ms(death.reclaim_not_before_ms, world_.now_ms()));
    world_.send_to(player, {Opcode::SMSG_CORPSE_LOCATION, std::move(payload)});
}

// ------------------------------------------------------------ world hooks ---

std::vector<Position> DeathService::graveyards_on_map(std::uint32_t map_id) const {
    std::vector<Position> out;
    if (auto* terrain = world_.services().get<ITerrain>()) {
        for (const auto& poi : terrain->points_of_interest(map_id, PoiKind::graveyard)) {
            out.push_back({poi.map_id, poi.x, poi.y, Facing::south});
        }
    }
    if (!out.empty()) return out;
    for (const auto& graveyard : graveyards_) {
        if (graveyard.position.map_id == map_id) out.push_back(graveyard.position);
    }
    return out;
}

// One plañidera per graveyard, once, as soon as 08 can spawn creatures.
void DeathService::spawn_spirit_healers() {
    if (spirit_healers_spawned_ || !config_.spawn_spirit_healers || config_.spirit_healer_entry == 0) return;
    auto* creatures = world_.services().get<ICreatures>();
    if (!creatures) return;
    spirit_healers_spawned_ = true;
    std::set<std::uint32_t> maps{0};
    for (const auto& graveyard : graveyards_) maps.insert(graveyard.position.map_id);
    std::size_t spawned = 0;
    for (auto map_id : maps) {
        for (const auto& position : graveyards_on_map(map_id)) {
            Position at = position;
            at.x += 1.0f;  // beside the graveyard, not on the spot where ghosts appear
            if (creatures->spawn(config_.spirit_healer_entry, at)) ++spawned;
        }
    }
    log::info("death.spirit_healers_spawned", {{"count", spawned}});
}

void DeathService::update(std::uint64_t elapsed_ms) {
    spawn_spirit_healers();
    const auto now = world_.now_ms();
    world_.for_each_player([&](Player& player) {
        auto* death = player.get<DeathComponent>();
        if (!death) return;
        // R10: the Debilidad only ticks while the player is online.
        if (death->weakness_remaining_ms > 0) {
            death->weakness_remaining_ms -= std::min(death->weakness_remaining_ms, elapsed_ms);
            if (death->weakness_remaining_ms == 0 && config_.weakness_spell_id != 0) {
                if (auto* spells = world_.services().get<ISpells>()) spells->remove_aura(player, config_.weakness_spell_id);
            }
        }
        if (death->state == State::corpse && now >= death->auto_release_at_ms) release_spirit(player, *death);  // R5
    });
}

// R12: back from a disconnection in the same state and place.
void DeathService::on_entered_world(Player& player) {
    auto* death = player.get<DeathComponent>();
    if (!death) return;
    if (death->weakness_remaining_ms > 0) set_weakness(player, *death, death->weakness_remaining_ms);
    // It died in a dungeon copy that closed meanwhile: 02 has put it at the
    // entrance, and there is no body to go back to.
    if (death->state != State::alive && is_instance_map(death->corpse.map_id) &&
        death->corpse.map_id != player.position.map_id) {
        revive(player, *death, player.position, config_.reclaim_health_pct / 100.0f, config_.reclaim_mana_pct / 100.0f,
               ResurrectSource::RESURRECT_CORPSE);
        return;
    }
    if (death->state == State::corpse && death->release_on_enter) {
        release_spirit(player, *death);
    } else if (death->state == State::corpse) {
        ByteBuffer died;
        died.write_u64(0);
        died.write_u8(static_cast<std::uint8_t>(death->killer_type));
        died.write_u8(0);
        died.write_u32(remaining_ms(death->auto_release_at_ms, world_.now_ms()));
        world_.send_to(player, {Opcode::SMSG_PLAYER_DIED, std::move(died)});
    } else if (death->state == State::ghost) {
        send_corpse_location(player, *death);
    }
}

}  // namespace tf::death
