#include "game/systems/s05_combat/combat.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"
#include "common/packet.hpp"
#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s06_spells.hpp"
#include "game/core/contracts/s07_death.hpp"
#include "game/core/contracts/s15_social.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s09_items.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/core/contracts/s17_zones.hpp"
#include "game/core/contracts/s19_moderation.hpp"
#include "game/core/contracts/s21_movement.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/core/contracts/s25_dungeons.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <cmath>

namespace tf::s05 {

namespace {

bool is_player(const Entity& e) { return e.guid().type() == GuidType::player; }
bool is_creature(const Entity& e) { return e.guid().type() == GuidType::creature; }

int level_of(const Entity& e) {
    if (is_player(e)) return static_cast<const Player&>(e).level;
    if (is_creature(e)) return static_cast<const Creature&>(e).level;
    return 1;
}

Faction faction_of(const Entity& e) {
    if (is_player(e)) return static_cast<const Player&>(e).faction;
    if (is_creature(e)) return static_cast<const Creature&>(e).faction;
    return Faction::none;
}

// Unit vector of a facing (y grows downwards, like the tile map).
void facing_vector(Facing facing, float& x, float& y) {
    x = 0.0f;
    y = 0.0f;
    switch (facing) {
        case Facing::south: y = 1.0f; break;
        case Facing::north: y = -1.0f; break;
        case Facing::east: x = 1.0f; break;
        case Facing::west: x = -1.0f; break;
    }
}

Facing facing_towards(const Position& from, const Position& to) {
    const float dx = to.x - from.x;
    const float dy = to.y - from.y;
    if (std::fabs(dx) >= std::fabs(dy)) return dx >= 0.0f ? Facing::east : Facing::west;
    return dy >= 0.0f ? Facing::south : Facing::north;
}

// Decision 7: the attacker is behind if it is in the defender's rear 180 degrees.
bool is_behind(const Entity& attacker, const Entity& defender) {
    float fx = 0.0f, fy = 0.0f;
    facing_vector(defender.position.facing, fx, fy);
    const float dot = fx * (attacker.position.x - defender.position.x) + fy * (attacker.position.y - defender.position.y);
    return dot < 0.0f;
}

// Float noise of positions and radii (1.50 - 0.35 - 0.35 is not exactly 0.80).
constexpr float kRangeEpsilon = 1e-3f;

AttackHitResult to_wire(HitOutcome outcome) {
    switch (outcome) {
        case HitOutcome::miss: return AttackHitResult::HIT_MISS;
        case HitOutcome::dodge: return AttackHitResult::HIT_DODGE;
        case HitOutcome::parry: return AttackHitResult::HIT_PARRY;
        case HitOutcome::block: return AttackHitResult::HIT_BLOCK;
        case HitOutcome::crit: return AttackHitResult::HIT_CRIT;
        case HitOutcome::normal: return AttackHitResult::HIT_NORMAL;
    }
    return AttackHitResult::HIT_NORMAL;
}

}  // namespace

Combat::Combat(World& world, CombatTuning tuning, std::uint64_t seed) : world_(world), tuning_(tuning), rng_(seed) {}

// ------------------------------------------------------------ queries ---

bool Combat::is_alive(const Entity& unit) const {
    const auto* stats = world_.services().get<IUnitStats>();
    return stats ? stats->is_alive(unit) : true;
}

UnitCombatChances Combat::chances_of(const Entity& unit) const {
    const auto* stats = world_.services().get<IUnitStats>();
    return stats ? stats->combat_chances(unit) : UnitCombatChances{};
}

bool Combat::in_combat(const Entity& unit) const {
    const auto* state = unit.get<CombatState>();
    return state && state->in_combat;
}

// R20 and decision 28: no friendly fire; players only fight players of the
// other faction, both level 10+ (novice protection), where the zone allows it.
bool Combat::can_attack(const Entity& attacker, const Entity& victim) const {
    if (attacker.guid() == victim.guid()) return false;
    if (attacker.position.map_id != victim.position.map_id) return false;
    if (!is_alive(attacker) || !is_alive(victim)) return false;
    // A GM in GM mode (19) cannot be attacked.
    if (is_player(victim)) {
        if (const auto* moderation = world_.services().get<IModeration>();
            moderation && moderation->is_gm_mode(static_cast<const Player&>(victim))) {
            return false;
        }
    }
    // Nor the spirit healer (07): a graveyard without her is of no use to the dead.
    // Nor a neutral NPC with a service (08, decision 22): it belongs to nobody's enemies.
    if (is_creature(victim)) {
        const auto& npc = static_cast<const Creature&>(victim);
        if (const auto* creatures = world_.services().get<ICreatures>()) {
            if (creatures->has_npc_flag(npc, NpcFlag::spirit_healer)) return false;
            const auto* info = creatures->info(npc.entry);
            // Nobody hits a neutral that is there to talk or just to live there.
            if (info && (info->npc_flags != 0 || (info->flags_extra & static_cast<std::uint32_t>(CreatureFlagExtra::civilian)) != 0) &&
                info->template_faction == static_cast<std::uint8_t>(CreatureFactionCode::neutral_passive)) {
                return false;
            }
        }
    }

    if (is_player(attacker) && is_player(victim)) {
        const auto& a = static_cast<const Player&>(attacker);
        const auto& v = static_cast<const Player&>(victim);
        if (a.faction == v.faction || a.faction == Faction::none || v.faction == Faction::none) return false;
        if (a.level < tuning_.pvp_novice_level || v.level < tuning_.pvp_novice_level) return false;
        const auto* zones = world_.services().get<IZones>();
        return zones && zones->pvp_allowed(a, v);
    }
    const Faction a = faction_of(attacker);
    const Faction v = faction_of(victim);
    if (a == Faction::none && v == Faction::none) return false;  // two monsters
    return a != v;
}

ObjectGuid Combat::top_threat(const Entity& creature) const {
    const auto* state = creature.get<CombatState>();
    return state ? state->threat_target : ObjectGuid{};
}

ObjectGuid Combat::victim_of(const Entity& attacker) const {
    const auto* state = attacker.get<CombatState>();
    return state ? state->victim : ObjectGuid{};
}

ObjectGuid Combat::selection(const Player& player) const {
    const auto* state = player.get<CombatState>();
    return state ? state->selection : ObjectGuid{};
}

ObjectGuid Combat::tapped_by(const Entity& creature) const {
    const auto* state = creature.get<CombatState>();
    return state ? state->tapped_by : ObjectGuid{};
}

std::vector<ObjectGuid> Combat::threat_list(const Entity& creature) const {
    std::vector<ObjectGuid> out;
    if (const auto* state = creature.get<CombatState>()) {
        for (const auto& entry : state->threat) out.push_back(entry.source);
    }
    return out;
}

float Combat::threat(const Entity& creature, ObjectGuid source) const {
    const auto* state = creature.get<CombatState>();
    if (!state) return 0.0f;
    for (const auto& entry : state->threat) {
        if (entry.source == source) return entry.threat;
    }
    return 0.0f;
}

// ------------------------------------------------------ weapons, range ---

std::optional<Combat::Weapon> Combat::weapon_of(const Entity& attacker, bool ranged) const {
    if (is_player(attacker)) {
        const auto& player = static_cast<const Player&>(attacker);
        const auto chances = chances_of(attacker);
        const auto* inventory = world_.services().get<IInventory>();
        const auto* items = world_.services().get<IItems>();
        const std::uint8_t slot = ranged ? tuning_.ranged_slot : tuning_.main_hand_slot;
        const std::uint32_t item_id = inventory ? inventory->equipped_item(player, slot) : 0;
        const ItemInfo* info = (item_id != 0 && items) ? items->info(item_id) : nullptr;
        if (info && info->weapon_speed_ms > 0) {
            return Weapon{info->damage_min, std::max(info->damage_min, info->damage_max), info->weapon_speed_ms,
                          DamageSchool::physical, ranged ? chances.ranged_attack_power : chances.attack_power};
        }
        if (ranged) return std::nullopt;  // auto shot needs a ranged weapon
        return Weapon{tuning_.unarmed_damage_min, tuning_.unarmed_damage_max, tuning_.unarmed_speed_ms,
                      DamageSchool::physical, chances.attack_power};
    }
    if (ranged) return std::nullopt;  // creature spells (06) cover ranged attacks
    CreatureAttack attack;
    if (is_creature(attacker)) {
        if (const auto* creatures = world_.services().get<ICreatures>()) {
            attack = creatures->attack_info(static_cast<const Creature&>(attacker));
        }
    }
    return Weapon{attack.min_damage, std::max(attack.min_damage, attack.max_damage),
                  std::max<std::uint32_t>(1, attack.attack_time_ms), static_cast<DamageSchool>(attack.school), 0.0f};
}

bool Combat::is_evading(const Entity& unit) const {
    if (!is_creature(unit)) return false;
    const auto* creatures = world_.services().get<ICreatures>();
    return creatures && creatures->is_evading(static_cast<const Creature&>(unit));
}

std::optional<AttackSwingError> Combat::attack_problem(const Entity& attacker, const Entity& victim, bool ranged) const {
    if (!is_alive(attacker)) return AttackSwingError::SWING_CANT_ATTACK;
    if (!is_alive(victim)) return AttackSwingError::SWING_DEAD_TARGET;
    if (!can_attack(attacker, victim) || is_evading(victim)) return AttackSwingError::SWING_CANT_ATTACK;
    if (ranged && !weapon_of(attacker, true)) return AttackSwingError::SWING_NO_RANGED_WEAPON;
    return std::nullopt;
}

// --------------------------------------------------------- auto attack ---

bool Combat::start_attack(Entity& attacker, Entity& victim, bool ranged) {
    if (attack_problem(attacker, victim, ranged)) return false;
    auto& state = attacker.get_or_add<CombatState>();
    active_.insert(attacker.guid());
    if (is_player(attacker)) state.selection = victim.guid();
    if (state.victim == victim.guid() && state.ranged == ranged) return true;  // repeating never swings faster
    // The swing timer is kept: changing target does not reset it (anti-cheat).
    state.victim = victim.guid();
    state.ranged = ranged;
    state.last_swing_error_ms.reset();
    send_attack_packet(Opcode::SMSG_ATTACK_START, attacker, victim.guid());
    // A creature that attacks someone has it on its threat table (decision 25).
    if (is_creature(attacker)) add_threat(attacker, victim, 0.0f);
    return true;
}

void Combat::stop_attack(Entity& attacker) {
    auto* state = attacker.get<CombatState>();
    if (!state || state->victim.empty()) return;
    const ObjectGuid victim = state->victim;
    state->victim = {};
    state->last_swing_error_ms.reset();
    send_attack_packet(Opcode::SMSG_ATTACK_STOP, attacker, victim);
}

void Combat::process_attack(Entity& attacker, CombatState& state) {
    Entity* victim = world_.find_entity(state.victim);
    if (!victim || !is_alive(attacker) || !is_alive(*victim) || !can_attack(attacker, *victim)) {
        stop_attack(attacker);
        return;
    }
    if (is_evading(*victim)) {  // it would come back for more once home: the attacker has to ask again
        send_swing_error(attacker, state, AttackSwingError::SWING_CANT_ATTACK, false);
        stop_attack(attacker);
        return;
    }
    const auto now = world_.now_ms();
    if (now < state.next_swing_ms) return;
    // Stunned, feared, asleep, incapacitated or pacified units do not swing (06 R16).
    if (const auto* spells = world_.services().get<ISpells>()) {
        constexpr std::uint32_t no_swing = ISpells::control_stunned | ISpells::control_feared | ISpells::control_asleep |
                                           ISpells::control_incapacitated | ISpells::control_pacified;
        if (spells->control_flags(attacker) & no_swing) return;
    }

    const auto weapon = weapon_of(attacker, state.ranged);
    if (!weapon) {  // the ranged weapon was unequipped
        send_swing_error(attacker, state, AttackSwingError::SWING_NO_RANGED_WEAPON, false);
        stop_attack(attacker);
        return;
    }

    // Edge-to-edge distance; a moving target gets the leeway of decision 5.
    float reach = state.ranged ? tuning_.ranged_reach : tuning_.melee_reach;
    if (const auto* movement = world_.services().get<IMovement>(); movement && movement->is_moving(*victim)) {
        reach += state.ranged ? tuning_.range_leeway : tuning_.melee_leeway;
    }
    float distance = 0.0f;
    if (const auto* visibility = world_.services().get<IVisibility>()) {
        distance = visibility->distance(attacker, *victim);
    } else {
        const float centre = std::hypot(attacker.position.x - victim->position.x, attacker.position.y - victim->position.y);
        distance = std::max(0.0f, centre - attacker.radius - victim->radius);
    }
    if (distance > reach + kRangeEpsilon) {
        // R4: the swing waits (timer kept, no swings stored) until it is in range.
        send_swing_error(attacker, state, AttackSwingError::SWING_NOT_IN_RANGE, true);
        return;
    }

    state.last_swing_error_ms.reset();
    state.next_swing_ms = now + swing_interval_ms(weapon->speed_ms, chances_of(attacker).haste_pct);
    // Copy what swing() needs: the swing may kill the victim and 08 may remove it.
    Entity& target = *victim;
    const Weapon w = *weapon;

    attacker.position.facing = facing_towards(attacker.position, target.position);  // the server turns the attacker
    const auto atk = chances_of(attacker);
    const auto def = chances_of(target);
    const AttackTableInput input{level_of(attacker), level_of(target), atk.hit_pct, atk.crit_pct, def.dodge_pct,
                                 def.parry_pct, def.block_pct, is_behind(attacker, target), state.ranged};
    std::uniform_real_distribution<double> percent(0.0, 100.0);
    std::uniform_real_distribution<double> unit(0.0, 1.0);
    const HitOutcome outcome = roll_attack_table(attack_chances(input, tuning_), percent(rng_));
    const double raw = weapon_raw_damage(w.min, w.max, unit(rng_), w.attack_power, w.speed_ms, tuning_);

    float reduction = 0.0f;
    if (w.school == DamageSchool::physical) {
        if (const auto* stats = world_.services().get<IUnitStats>()) {
            reduction = armor_reduction(static_cast<float>(stats->armor(target)), level_of(attacker), tuning_);
        }
    }
    const PhysicalHit hit = physical_damage(raw, outcome, def.block_value, reduction, 0.0f, tuning_);
    metrics().increment("combat.swings");
    apply_damage(attacker, target, hit.amount, w.school, 0, to_wire(outcome), hit.blocked);
}

// --------------------------------------------------------------- damage ---

std::uint32_t Combat::deal_damage(Entity& attacker, Entity& victim, std::uint32_t amount, DamageSchool school,
                                  std::uint32_t spell_id, bool critical, bool mitigated) {
    std::uint32_t final_amount = amount;
    if (!mitigated && amount > 0) {
        float reduction = 0.0f;
        if (const auto* stats = world_.services().get<IUnitStats>()) {
            if (school == DamageSchool::physical) {
                reduction = armor_reduction(static_cast<float>(stats->armor(victim)), level_of(attacker), tuning_);
            } else {
                const auto resistance = stats->derived(victim).resistances[static_cast<std::size_t>(school) - 1];
                reduction = resistance_reduction(resistance, level_of(attacker), tuning_);
            }
        }
        final_amount = std::max<std::uint32_t>(1, static_cast<std::uint32_t>(std::floor(amount * (1.0 - reduction))));
    }
    return apply_damage(attacker, victim, final_amount, school, spell_id,
                        critical ? AttackHitResult::HIT_CRIT : AttackHitResult::HIT_NORMAL, 0);
}

std::uint32_t Combat::apply_damage(Entity& attacker, Entity& victim, std::uint32_t amount, DamageSchool school,
                                   std::uint32_t spell_id, AttackHitResult result, std::uint32_t blocked) {
    auto* stats = world_.services().get<IUnitStats>();
    if (!stats) {
        metrics().increment("combat.no_stats_service");
        return 0;
    }
    if (!stats->is_alive(victim)) return 0;
    if (is_evading(victim)) return 0;  // immune: no damage, no threat, no tap, nobody enters combat
    if (is_player(victim)) {  // who tests the game (19): the blow lands and takes nothing
        const auto* moderation = world_.services().get<IModeration>();
        if (moderation && moderation->is_immortal(static_cast<const Player&>(victim))) amount = 0;
    }

    // Aura modifiers (06) and the Debilidad del retorno (07), then shields.
    if (amount > 0) {
        double scaled = amount;
        if (auto* spells = world_.services().get<ISpells>()) {
            scaled *= (100.0 + spells->aura_modifier(attacker, ISpells::AuraModifier::damage_done_pct)) / 100.0;
            scaled *= (100.0 + spells->aura_modifier(victim, ISpells::AuraModifier::damage_taken_pct)) / 100.0;
        }
        if (auto* death = world_.services().get<IDeath>(); death && is_player(attacker)) {
            scaled *= death->damage_done_multiplier(static_cast<const Player&>(attacker));
        }
        if (is_creature(attacker) && is_instance_map(attacker.position.map_id)) {  // group size (25)
            if (auto* dungeons = world_.services().get<IDungeons>(); dungeons && scaled >= 1.0) {
                scaled = std::max(1.0, scaled * dungeons->damage_multiplier(attacker));
            }
        }
        // 08: group size, enrage and the shield of a boss (melee swings carry theirs in attack_info).
        if (const auto* creatures = world_.services().get<ICreatures>()) {
            if (is_creature(attacker) && spell_id != 0) scaled *= creatures->spell_damage_multiplier(static_cast<const Creature&>(attacker));
            if (is_creature(victim)) scaled *= creatures->damage_taken_multiplier(static_cast<const Creature&>(victim));
        }
        amount = static_cast<std::uint32_t>(std::max(0.0, std::floor(scaled)));
        if (auto* spells = world_.services().get<ISpells>()) amount = spells->absorb_damage(victim, amount, school);
    }

    // Any attack, even a miss, is a hostile action (R19, R18).
    mark_hostile(attacker);
    mark_hostile(victim);
    claim_tap(victim, attacker);

    std::uint32_t applied = 0;
    if (amount > 0) applied = static_cast<std::uint32_t>(-stats->modify_health(victim, -static_cast<std::int32_t>(amount)));
    const std::uint32_t overkill = amount > applied ? amount - applied : 0;

    if (is_creature(victim)) add_threat(victim, attacker, static_cast<float>(amount) * tuning_.threat_per_damage);
    if (is_creature(attacker) && is_player(victim)) add_threat(attacker, victim, 0.0f);

    const bool critical = result == AttackHitResult::HIT_CRIT;
    if (amount > 0) world_.events().publish(DamageDealt{attacker.guid(), victim.guid(), amount, school, spell_id, critical});

    Packet log{Opcode::SMSG_DAMAGE_LOG, {}};
    log.payload.write_u64(attacker.guid().raw);
    log.payload.write_u64(victim.guid().raw);
    log.payload.write_u32(spell_id);
    log.payload.write_u32(amount);
    log.payload.write_u8(static_cast<std::uint8_t>(school));
    log.payload.write_u8(static_cast<std::uint8_t>(result));
    log.payload.write_u8(critical ? 1 : 0);
    log.payload.write_u32(blocked);
    log.payload.write_u32(overkill);
    if (auto* visibility = world_.services().get<IVisibility>()) {
        visibility->send_to_nearby(attacker, log, true);
    } else {
        if (is_player(attacker)) world_.send_to(static_cast<Player&>(attacker), log);
        if (is_player(victim)) world_.send_to(static_cast<Player&>(victim), log);
    }

    if (stats->health(victim) == 0) handle_kill(attacker, victim);
    return amount;
}

std::uint32_t Combat::heal(Entity& healer, Entity& target, std::uint32_t amount, std::uint32_t spell_id) {
    auto* stats = world_.services().get<IUnitStats>();
    if (!stats || !stats->is_alive(target) || amount == 0) return 0;
    const auto applied = static_cast<std::uint32_t>(std::max(0, stats->modify_health(target, static_cast<std::int32_t>(amount))));
    world_.events().publish(HealingDone{healer.guid(), target.guid(), applied, spell_id});

    // Decision 25: 0.5 threat per point of effective healing, split between the
    // creatures in combat with the healed unit.
    std::vector<Entity*> creatures;
    for (ObjectGuid guid : active_) {
        Entity* creature = world_.find_creature(guid);
        const auto* state = creature ? creature->get<CombatState>() : nullptr;
        if (!state || !state->in_combat) continue;
        const bool hates_target = std::any_of(state->threat.begin(), state->threat.end(),
                                              [&](const ThreatEntry& e) { return e.source == target.guid(); });
        if (hates_target) creatures.push_back(creature);
    }
    if (!creatures.empty() && applied > 0) {
        const float each = static_cast<float>(applied) * tuning_.heal_threat_mult / static_cast<float>(creatures.size());
        for (Entity* creature : creatures) add_threat(*creature, healer, each);
    }
    return applied;
}

namespace {

void forget_tap(CombatState& state) {
    state.tapped_by = {};
    state.tapped_group = 0;
    state.tapped_members.clear();
}

}  // namespace

void Combat::handle_kill(Entity& killer, Entity& victim) {
    const ObjectGuid victim_guid = victim.guid();
    if (is_player(victim)) {
        auto& player = static_cast<Player&>(victim);
        metrics().increment("combat.kills.player");
        if (is_player(killer)) {
            log::info("combat.pvp_kill", {{"killer_id", killer.guid().counter()},
                                          {"victim_id", victim_guid.counter()},
                                          {"level_diff", level_of(killer) - level_of(victim)}});
        }
        unit_died(victim);
        if (auto* death = world_.services().get<IDeath>()) death->kill_player(player, killer.guid());
        return;
    }

    auto& creature = static_cast<Creature&>(victim);
    metrics().increment("combat.kills.creature");
    CreatureKilled event{victim_guid, creature.entry, creature.level, killer.guid(), {}};
    if (const auto* state = creature.get<CombatState>()) {
        event.tapped_by = state->tapped_by;
        event.tapped_group = state->tapped_group;
        event.tapped_members = state->tapped_members;
    }
    unit_died(victim);
    if (auto* state = creature.get<CombatState>()) {
        state->threat.clear();
        state->threat_target = {};
        forget_tap(*state);
    }
    active_.erase(victim_guid);
    // Last: 08 reacts (corpse or despawn) and the creature may be gone afterwards.
    world_.events().publish(event);
}

void Combat::unit_died(Entity& unit) {
    stop_attacks_on(unit.guid());
    stop_attack(unit);
    remove_from_threat_tables(unit.guid());
    if (auto* state = unit.get<CombatState>(); state && state->in_combat) leave_combat(unit, *state);
}

// --------------------------------------------------------------- threat ---

void Combat::add_threat(Entity& creature, const Entity& source, float amount) {
    if (!is_creature(creature) || creature.guid() == source.guid() || is_evading(creature)) return;
    if (!is_alive(creature)) return;  // the blow that kills may add threat afterwards
    if (const auto* spells = world_.services().get<ISpells>(); spells && amount > 0) {
        amount *= static_cast<float>(std::max(0, 100 + spells->aura_modifier(source, ISpells::AuraModifier::threat_pct))) / 100.0f;
    }
    auto& state = creature.get_or_add<CombatState>();
    auto it = std::find_if(state.threat.begin(), state.threat.end(),
                           [&](const ThreatEntry& e) { return e.source == source.guid(); });
    if (it == state.threat.end()) {
        state.threat.push_back({source.guid(), 0.0f});
        it = state.threat.end() - 1;
        if (auto* creatures = world_.services().get<ICreatures>()) creatures->wake(creature.guid());
    }
    it->threat = std::max(0.0f, it->threat + amount);
    mark_hostile(creature);
    // Being on a threat table means being in combat (decision 24).
    if (Entity* src = world_.find_entity(source.guid())) mark_hostile(*src);
    choose_threat_target(creature, state);
}

// R16: the current target keeps the creature until someone passes it by 10 %
// in melee range or 30 % further away.
void Combat::choose_threat_target(Entity& creature, CombatState& state) {
    if (state.threat.empty()) {
        state.threat_target = {};
        return;
    }
    auto highest_of = [&](ObjectGuid except) {
        const ThreatEntry* best = nullptr;
        for (const auto& e : state.threat) {
            if (e.source == except) continue;
            if (!best || e.threat > best->threat) best = &e;
        }
        return best;
    };
    auto current = std::find_if(state.threat.begin(), state.threat.end(),
                                [&](const ThreatEntry& e) { return e.source == state.threat_target; });
    if (current == state.threat.end()) {
        state.threat_target = highest_of({})->source;
        return;
    }
    const ThreatEntry* challenger = highest_of(current->source);
    if (!challenger) return;
    float pct = tuning_.threat_ranged_pct;
    if (const Entity* other = world_.find_entity(challenger->source)) {
        const auto* visibility = world_.services().get<IVisibility>();
        if (visibility && visibility->distance(creature, *other) <= tuning_.melee_reach) pct = tuning_.threat_melee_pct;
    }
    if (challenger->threat > current->threat * pct / 100.0f) {
        state.threat_target = challenger->source;
        metrics().increment("combat.threat_switch");
    }
}

void Combat::claim_tap(Entity& creature, const Entity& source) {
    if (!is_creature(creature) || !is_player(source) || is_evading(creature)) return;
    auto& state = creature.get_or_add<CombatState>();
    if (!state.tapped_by.empty()) return;
    state.tapped_by = source.guid();
    if (const auto* social = world_.services().get<ISocial>()) {
        state.tapped_group = social->group_id(static_cast<const Player&>(source));
        if (state.tapped_group != 0) state.tapped_members = social->group_members(state.tapped_group);
    }
}

void Combat::clear_threat(Entity& creature) {
    auto* state = creature.get<CombatState>();
    if (!state) return;
    state->threat.clear();
    state->threat_target = {};
    forget_tap(*state);  // R18: evading wipes the loot rights
}

void Combat::remove_threat(Entity& creature, ObjectGuid source) {
    auto* state = creature.get<CombatState>();
    if (!state) return;
    std::erase_if(state->threat, [&](const ThreatEntry& e) { return e.source == source; });
    choose_threat_target(creature, *state);
}

void Combat::remove_from_threat_tables(ObjectGuid unit) {
    for (ObjectGuid guid : std::vector<ObjectGuid>(active_.begin(), active_.end())) {
        Creature* creature = world_.find_creature(guid);
        auto* state = creature ? creature->get<CombatState>() : nullptr;
        if (!state) continue;
        const auto before = state->threat.size();
        std::erase_if(state->threat, [&](const ThreatEntry& e) { return e.source == unit; });
        if (state->threat.size() != before) choose_threat_target(*creature, *state);
    }
}

bool Combat::on_any_threat_table(ObjectGuid unit) const {
    for (ObjectGuid guid : active_) {
        const Creature* creature = const_cast<World&>(world_).find_creature(guid);
        const auto* state = creature ? creature->get<CombatState>() : nullptr;
        if (!state) continue;
        for (const auto& e : state->threat) {
            if (e.source == unit) return true;
        }
    }
    return false;
}

// 07 (death): the unit stops attacking, nobody keeps attacking it, it leaves
// every threat table and its combat flag drops at once.
void Combat::stop_combat(Entity& unit) {
    stop_attack(unit);
    stop_attacks_on(unit.guid());
    remove_from_threat_tables(unit.guid());
    if (auto* state = unit.get<CombatState>(); state && state->in_combat) leave_combat(unit, *state);
}

void Combat::stop_attacks_on(ObjectGuid victim) {
    for (ObjectGuid guid : std::vector<ObjectGuid>(active_.begin(), active_.end())) {
        Entity* attacker = world_.find_entity(guid);
        const auto* state = attacker ? attacker->get<CombatState>() : nullptr;
        if (state && state->victim == victim) stop_attack(*attacker);
    }
}

// --------------------------------------------------------- combat state ---

void Combat::mark_hostile(Entity& unit) {
    auto& state = unit.get_or_add<CombatState>();
    state.last_hostile_ms = world_.now_ms();
    active_.insert(unit.guid());
    if (!state.in_combat) enter_combat(unit, state);
}

void Combat::enter_combat(Entity& unit, CombatState& state) {
    state.in_combat = true;
    world_.events().publish(EnteredCombat{unit.guid()});
    if (is_player(unit)) send_combat_state(static_cast<Player&>(unit), true);
}

void Combat::leave_combat(Entity& unit, CombatState& state) {
    state.in_combat = false;
    world_.events().publish(LeftCombat{unit.guid()});
    if (is_player(unit)) send_combat_state(static_cast<Player&>(unit), false);
}

void Combat::update() {
    const auto now = world_.now_ms();
    for (ObjectGuid guid : std::vector<ObjectGuid>(active_.begin(), active_.end())) {
        Entity* unit = world_.find_entity(guid);
        auto* state = unit ? unit->get<CombatState>() : nullptr;
        if (!state) {
            active_.erase(guid);
            continue;
        }
        if (is_creature(*unit)) {  // threat entries of units that left or died
            const auto before = state->threat.size();
            std::erase_if(state->threat, [&](const ThreatEntry& e) {
                const Entity* source = world_.find_entity(e.source);
                return !source || !is_alive(*source);
            });
            if (state->threat.size() != before) choose_threat_target(*unit, *state);
        }
        if (!state->victim.empty()) process_attack(*unit, *state);

        // The attack may have killed and removed someone: look the unit up again.
        unit = world_.find_entity(guid);
        state = unit ? unit->get<CombatState>() : nullptr;
        if (!state) {
            active_.erase(guid);
            continue;
        }
        // R19: out of combat after 5 s without hostile actions and off every threat table.
        if (state->in_combat && now - state->last_hostile_ms >= tuning_.out_of_combat_ms) {
            const bool still_hated = is_creature(*unit) ? !state->threat.empty() : on_any_threat_table(guid);
            if (!still_hated) leave_combat(*unit, *state);
        }
        if (!state->in_combat && state->victim.empty() && state->threat.empty()) active_.erase(guid);
    }
}

void Combat::entered_world(ObjectGuid guid) {
    const Player* player = world_.find_player(guid);
    if (player && in_combat(*player)) send_combat_state(*player, true);
}

void Combat::send_combat_state(const Player& player, bool in_combat) {
    Packet packet{Opcode::SMSG_COMBAT_STATE, {}};
    packet.payload.write_u8(in_combat ? 1 : 0);
    world_.send_to(player, std::move(packet));
}

void Combat::forget(ObjectGuid unit) {
    stop_attacks_on(unit);
    remove_from_threat_tables(unit);
    active_.erase(unit);
}

void Combat::player_died(ObjectGuid player) {
    if (Entity* unit = world_.find_entity(player)) unit_died(*unit);
}

// ------------------------------------------------------------- opcodes ---

void Combat::handle_set_selection(Player& player, ObjectGuid target) {
    auto& state = player.get_or_add<CombatState>();
    const auto now = world_.now_ms();
    if (now - state.selection_window_ms >= 1000 || state.selections_in_window == 0) {
        state.selection_window_ms = now;
        state.selections_in_window = 0;
    }
    if (++state.selections_in_window > tuning_.max_selections_per_second) {  // R25
        metrics().increment("combat.rate_limited");
        log::info("combat.rate_limited", {{"character_id", player.guid().counter()}, {"opcode", "CMSG_SET_SELECTION"}});
        return;
    }
    if (target.empty()) {
        state.selection = {};
        return;
    }
    const Entity* unit = world_.find_entity(target);
    const auto* visibility = world_.services().get<IVisibility>();
    if (!unit || unit->position.map_id != player.position.map_id || (visibility && !visibility->can_see(player, target))) {
        metrics().increment("combat.selection_rejected");  // R24: never what you cannot see
        return;
    }
    state.selection = target;
}

void Combat::handle_attack_start(Player& player, ObjectGuid target, bool ranged) {
    if (!is_alive(player)) return;
    auto& state = player.get_or_add<CombatState>();
    Entity* victim = world_.find_entity(target);
    const auto* visibility = world_.services().get<IVisibility>();
    if (!victim || (visibility && !visibility->can_see(player, target))) {
        metrics().increment("combat.attack_rejected");
        send_swing_error(player, state, AttackSwingError::SWING_CANT_ATTACK, false);
        return;
    }
    if (const auto problem = attack_problem(player, *victim, ranged)) {
        metrics().increment("combat.attack_rejected");
        send_swing_error(player, state, *problem, false);
        return;
    }
    start_attack(player, *victim, ranged);
}

void Combat::send_swing_error(Entity& attacker, CombatState& state, AttackSwingError reason, bool rate_limited) {
    if (!is_player(attacker)) return;
    const auto now = world_.now_ms();
    if (rate_limited && state.last_swing_error_ms && now - *state.last_swing_error_ms < tuning_.swing_error_interval_ms) return;
    if (rate_limited) state.last_swing_error_ms = now;
    Packet packet{Opcode::SMSG_ATTACK_SWING_ERROR, {}};
    packet.payload.write_u8(static_cast<std::uint8_t>(reason));
    world_.send_to(static_cast<Player&>(attacker), std::move(packet));
}

void Combat::send_attack_packet(Opcode opcode, const Entity& attacker, ObjectGuid victim) {
    Packet packet{opcode, {}};
    packet.payload.write_u64(attacker.guid().raw);
    packet.payload.write_u64(victim.raw);
    if (auto* visibility = world_.services().get<IVisibility>()) {
        visibility->send_to_nearby(attacker, packet, true);
    } else if (is_player(attacker)) {
        world_.send_to(static_cast<const Player&>(attacker), std::move(packet));
    }
}

}  // namespace tf::s05
