#include "game/systems/s03_stats/unit_stats.hpp"

#include "common/db/database.hpp"
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s06_spells.hpp"
#include "game/core/contracts/s09_items.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/systems/s03_stats/formulas.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace tf::s03 {

namespace {

// Equipment slots of docs/sistemas/10-inventario-y-equipo.md (0-16).
constexpr std::uint8_t kEquipmentSlots = 17;
constexpr std::uint8_t kMainHandSlot = 14;
constexpr std::uint8_t kOffHandSlot = 15;

const char* power_code(PowerType type) {
    switch (type) {
        case PowerType::mana: return "mana";
        case PowerType::rage: return "rage";
        case PowerType::energy: return "energy";
        case PowerType::focus: return "focus";
        default: return "none";
    }
}

std::uint32_t floor_u32(double value) { return value <= 0 ? 0u : static_cast<std::uint32_t>(std::floor(value + 1e-9)); }

UnitStatBonuses& operator+=(UnitStatBonuses& a, const UnitStatBonuses& b) {
    for (std::size_t i = 0; i < a.primary.size(); ++i) a.primary[i] += b.primary[i];
    a.max_health += b.max_health;
    a.max_power += b.max_power;
    a.armor += b.armor;
    a.attack_power += b.attack_power;
    a.ranged_attack_power += b.ranged_attack_power;
    a.spell_power += b.spell_power;
    a.mana_per_5 += b.mana_per_5;
    a.block_value += b.block_value;
    for (std::size_t i = 0; i < a.resistances.size(); ++i) a.resistances[i] += b.resistances[i];
    for (std::size_t i = 0; i < a.ratings.size(); ++i) a.ratings[i] += b.ratings[i];
    return a;
}

// Every aura modifier of 06 as one bonus block (codes in contracts/s03_stats.hpp).
UnitStatBonuses aura_bonuses(const ISpells& spells, const Entity& unit) {
    UnitStatBonuses b;
    for (std::uint8_t i = 0; i < 5; ++i) b.primary[i] = spells.aura_stat_modifier(unit, i);
    b.max_health = spells.aura_stat_modifier(unit, stat_mod::max_health);
    b.max_power = spells.aura_stat_modifier(unit, stat_mod::max_power);
    b.armor = spells.aura_stat_modifier(unit, stat_mod::armor);
    b.attack_power = spells.aura_stat_modifier(unit, stat_mod::attack_power);
    b.ranged_attack_power = spells.aura_stat_modifier(unit, stat_mod::ranged_attack_power);
    b.spell_power = spells.aura_stat_modifier(unit, stat_mod::spell_power);
    b.mana_per_5 = spells.aura_stat_modifier(unit, stat_mod::mana_per_5);
    for (std::uint8_t i = 0; i < kMagicSchoolCount; ++i) {
        b.resistances[i] = spells.aura_stat_modifier(unit, static_cast<std::uint8_t>(stat_mod::resistance_base + i));
    }
    for (std::uint8_t i = 0; i < kCombatRatingCount; ++i) {
        b.ratings[i] = spells.aura_stat_modifier(unit, static_cast<std::uint8_t>(stat_mod::rating_base + i));
    }
    return b;
}

std::uint32_t non_negative(std::int64_t v) { return static_cast<std::uint32_t>(std::max<std::int64_t>(v, 0)); }

}  // namespace

// ------------------------------------------------------------ state ---

StatsState& UnitStatsService::mutable_state(const Entity& unit) const {
    // See the header: lazy regeneration needs to write on reads.
    return const_cast<UnitStatsService*>(this)->synced(const_cast<Entity&>(unit));
}

StatsState& UnitStatsService::state(Entity& unit) {
    auto& s = synced(unit);
    list(unit, s);
    return s;
}

void UnitStatsService::list(const Entity& unit, StatsState& s) {
    if (s.listed || unit.guid().type() != GuidType::creature) return;  // players are always visited
    s.listed = true;
    active_.push_back(unit.guid());
}

bool UnitStatsService::at_rest(const StatsState& s) const {
    if (s.was_in_combat || s.sitting) return false;
    if (s.health == 0) return true;
    if (s.health < s.max_health || s.secondary > 0) return false;
    return power_info(s).decay_per_tick > 0 ? s.power <= 0 : s.power >= s.max_power;
}

StatsState& UnitStatsService::synced(Entity& unit) {
    auto& s = unit.get_or_add<StatsState>();
    if (!s.initialized) {
        if (auto* creature = dynamic_cast<Creature*>(&unit); creature && !s.creature) {
            init_creature(*creature, creature->level, 0);
            return s;
        }
        initialize(unit, s, "init");
    }
    sync(unit, s);
    return s;
}

std::uint8_t UnitStatsService::level_of(const Entity& unit) const {
    if (const auto* p = dynamic_cast<const Player*>(&unit)) return p->level;
    if (const auto* c = dynamic_cast<const Creature*>(&unit)) return c->level;
    return 1;
}

void UnitStatsService::initialize(Entity& unit, StatsState& s, std::string_view trigger) {
    const auto now = world_.now_ms();
    compute(unit, s);
    s.last_continuous_ms = now;
    s.next_tick_ms = now + data_.constants().regen_tick_ms;
    s.was_in_combat = in_combat(unit, s);
    s.out_of_combat_since_ms = now;
    apply_login_values(unit, s);
    s.initialized = true;
    s.send_now = true;
    list(unit, s);
    metrics().increment("stats_recalc_total." + std::string(trigger));
}

// R17: what the unit has when it appears. With saved values, the regeneration
// pending since the save is applied as if it had been out of combat.
void UnitStatsService::apply_login_values(Entity& unit, StatsState& s) {
    const auto& info = power_info(s);
    const auto& secondary_info = data_.secondary(s.secondary_type);
    auto on_login = [](OnEvent rule, double saved, double max) {
        switch (rule) {
            case OnEvent::zero: return 0.0;
            case OnEvent::max: return max;
            case OnEvent::keep: return std::min(saved, max);
        }
        return 0.0;
    };
    if (!s.restore) {  // brand new character or creature: full
        s.health = s.max_health;
        s.power = s.power_type == PowerType::mana ? s.max_power : on_login(info.on_login, s.max_power, s.max_power);
        s.secondary = 0;
        return;
    }
    const auto saved = *s.restore;
    s.restore.reset();
    const auto now_unix = db::unix_now();
    const auto elapsed_ms = static_cast<std::uint64_t>(std::max<std::int64_t>(now_unix - saved.saved_at, 0)) * 1000;
    const auto ticks = elapsed_ms / data_.constants().regen_tick_ms;
    s.health = std::min(saved.health, s.max_health);
    if (s.health > 0) {  // the dead do not regenerate: 07 resurrects them
        const double regen = std::floor(health_tick_amount(unit, s));
        s.health = static_cast<std::uint32_t>(std::min<double>(s.health + regen * static_cast<double>(ticks), s.max_health));
    }
    s.power = on_login(info.on_login, saved.power, s.max_power);
    if (s.power_type == PowerType::mana && s.health > 0) {
        const double regen = std::floor(mana_tick_amount(unit, s, true));
        s.power = std::min<double>(s.power + regen * static_cast<double>(ticks), s.max_power);
    }
    s.secondary = static_cast<std::uint32_t>(on_login(secondary_info.on_login, saved.secondary, s.secondary_max));
}

// Totals: base(class, level) + race + gear + auras, never below 0 (R1, R19),
// and the derived values of the spec table.
void UnitStatsService::compute(Entity& unit, StatsState& s) {
    const auto& c = data_.constants();
    const auto level = level_of(unit);
    UnitStatBonuses bonus;
    DerivedStats d;
    bool has_weapon = false, has_shield = false;

    auto* player = dynamic_cast<Player*>(&unit);
    if (player) {
        if (auto* inventory = world_.services().get<IInventory>()) {
            if (auto* items = world_.services().get<IItems>()) {
                for (std::uint8_t slot = 0; slot < kEquipmentSlots; ++slot) {
                    const auto item = inventory->equipped_item(*player, slot);
                    if (item == 0) continue;
                    const auto b = items->stat_bonuses(item);
                    bonus += b;
                    if (slot == kMainHandSlot && b.weapon_speed_ms > 0) {
                        d.main_hand_speed_ms = b.weapon_speed_ms;
                        has_weapon = true;
                    }
                    if (slot == kOffHandSlot) {
                        if (b.shield) has_shield = true;
                        else if (b.weapon_speed_ms > 0) d.off_hand_speed_ms = b.weapon_speed_ms;
                    }
                }
            }
        }
    }
    std::array<std::int32_t, 5> primary_pct{};
    if (auto* spells = world_.services().get<ISpells>()) {
        bonus += aura_bonuses(*spells, unit);
        for (std::uint8_t i = 0; i < 5; ++i) primary_pct[i] = spells->aura_stat_pct(unit, i);
    }
    // Auras in percent come last: they also count gear and flat bonuses.
    auto primary_total = [&](std::size_t i, std::int32_t base) {
        return static_cast<std::int32_t>(std::max<std::int64_t>(static_cast<std::int64_t>(base + bonus.primary[i]) * (100 + primary_pct[i]) / 100, 0));
    };

    const ClassInfo* klass = player ? data_.class_info(player->class_id) : nullptr;
    const LevelStats* table = player ? data_.level_stats(player->class_id, level) : nullptr;
    if (player && (!klass || !table)) {
        log::warn("stats.unknown_class", {{"guid", unit.guid().raw}, {"class", player->class_id}});
    }

    if (player && klass && table) {
        const auto race = data_.race_mods(player->race_id);
        for (std::size_t i = 0; i < 5; ++i) {
            s.base[i] = table->stats[i] + race[i];
            s.total[i] = primary_total(i, s.base[i]);
        }
        const auto str = s.total[0], agi = s.total[1], sta = s.total[2], intel = s.total[3];
        s.max_health = s03::max_health(table->base_health, sta, bonus.max_health);
        s.power_type = klass->power;
        s.secondary_type = klass->secondary;
        s.power_regen_mult = klass->power_regen_mult;
        s.base_mana = table->base_mana;
        if (s.power_type == PowerType::mana) {
            s.max_power = max_mana(table->base_mana, intel, bonus.max_power);
        } else {
            const auto& info = data_.power(s.power_type);
            s.max_power = std::clamp<std::uint32_t>(non_negative(static_cast<std::int64_t>(info.max_default) + bonus.max_power), 0,
                                                    info.max_cap);
        }
        s.secondary_max = data_.secondary(s.secondary_type).max_default;
        s.armor = non_negative(static_cast<std::int64_t>(bonus.armor) + 2LL * agi);

        const auto conv = data_.conversion(player->class_id, level);
        auto pct = [&](CombatRating r) {
            return rating_percent(bonus.ratings[static_cast<std::size_t>(r)], data_.points_per_percent(r, level));
        };
        d.attack_power = non_negative(static_cast<std::int64_t>(melee_attack_power(klass->melee_ap, str, agi, level)) + bonus.attack_power);
        d.ranged_attack_power =
            non_negative(static_cast<std::int64_t>(ranged_attack_power(klass->ranged_ap, agi, level)) + bonus.ranged_attack_power);
        d.crit_melee = c.base_crit_pct + stat_percent(agi, conv.agi_per_crit) + pct(CombatRating::crit_melee);
        d.crit_ranged = c.base_crit_pct + stat_percent(agi, conv.agi_per_crit) + pct(CombatRating::crit_ranged);
        d.crit_spell = s.power_type == PowerType::mana
                           ? c.base_spell_crit_pct + stat_percent(intel, conv.int_per_spell_crit) + pct(CombatRating::crit_spell)
                           : 0.0f;
        d.dodge = c.base_dodge_pct + stat_percent(agi, conv.agi_per_dodge) + pct(CombatRating::dodge);
        d.parry = klass->can_parry && has_weapon ? c.base_parry_pct + pct(CombatRating::parry) : 0.0f;
        d.block = klass->can_block && has_shield ? c.base_block_pct + pct(CombatRating::block) : 0.0f;
        d.block_value = d.block > 0 ? non_negative(static_cast<std::int64_t>(bonus.block_value) + str / 2) : 0;
        d.haste = pct(CombatRating::haste);
        d.hit_melee = pct(CombatRating::hit_melee);
        d.hit_spell = pct(CombatRating::hit_spell);
    } else {
        // Creatures (or anything without a class): base from init_creature.
        const CreatureBase base = s.creature.value_or(CreatureBase{});
        for (std::size_t i = 0; i < 5; ++i) {
            s.base[i] = 0;
            s.total[i] = primary_total(i, 0);
        }
        s.max_health = static_cast<std::uint32_t>(std::max<std::int64_t>(std::llround(static_cast<double>(base.health) * s.health_scale) + bonus.max_health, 1));
        s.base_mana = base.mana;
        s.power_type = base.mana > 0 ? PowerType::mana : PowerType::none;
        s.max_power = base.mana > 0 ? non_negative(static_cast<std::int64_t>(base.mana) + bonus.max_power) : 0;
        s.secondary_type = SecondaryPower::none;
        s.secondary_max = 0;
        s.power_regen_mult = 1.0f;
        s.armor = non_negative(static_cast<std::int64_t>(base.armor) + bonus.armor);
        d.attack_power = non_negative(static_cast<std::int64_t>(base.attack_power) + bonus.attack_power);
        d.crit_melee = c.base_crit_pct;
        d.dodge = c.base_dodge_pct;
        d.parry = c.base_parry_pct;
    }
    d.spell_power = non_negative(bonus.spell_power);
    d.mana_per_5 = non_negative(bonus.mana_per_5);
    d.resistances = bonus.resistances;
    if (const auto* spells = world_.services().get<ISpells>()) {  // auras in percentage (06)
        using Mod = ISpells::AuraModifier;
        s.armor = non_negative(static_cast<std::int64_t>(s.armor) * (100 + spells->aura_modifier(unit, Mod::armor_pct)) / 100);
        const auto crit = static_cast<float>(spells->aura_modifier(unit, Mod::crit_pct));
        d.crit_melee += crit;
        d.crit_ranged += crit;
        d.crit_spell += crit;
        d.haste += static_cast<float>(spells->aura_modifier(unit, Mod::haste_pct));
        s.power_regen_mult *= static_cast<float>(std::max(0, 100 + spells->aura_modifier(unit, Mod::power_regen_pct))) / 100.0f;
    }
    s.derived = d;
}

// ------------------------------------------------------ regeneration ---

bool UnitStatsService::in_combat(const Entity& unit, const StatsState& s) const {
    if (auto* combat = world_.services().get<ICombat>()) return combat->in_combat(unit);
    return s.combat_flag;
}

double UnitStatsService::health_tick_amount(const Entity& unit, const StatsState& s) const {
    if (s.creature) return s.creature->regen_health ? s.max_health * data_.constants().creature_ooc_health_regen_pct / 100.0 : 0.0;
    const auto* player = dynamic_cast<const Player*>(&unit);
    const ClassInfo* klass = player ? data_.class_info(player->class_id) : nullptr;
    return klass ? health_regen_per_tick(*klass, s.total[static_cast<int>(Stat::spirit)]) : 0.0;
}

double UnitStatsService::mana_tick_amount(const Entity& unit, const StatsState& s, bool spirit_part) const {
    double amount = mana_base_regen_per_tick(s.base_mana, s.derived.mana_per_5, data_.constants());
    if (!spirit_part) return amount;
    const auto* player = dynamic_cast<const Player*>(&unit);
    if (const ClassInfo* klass = player ? data_.class_info(player->class_id) : nullptr) {
        amount += mana_spirit_regen_per_tick(*klass, s.total[static_cast<int>(Stat::spirit)], s.total[static_cast<int>(Stat::intellect)]);
    }
    return amount;
}

void UnitStatsService::sync(Entity& unit, StatsState& s) {
    if (!s.initialized) return;
    const auto now = world_.now_ms();
    // At rest every tick would do nothing: hours of them are skipped at once.
    if (s.next_tick_ms <= now && at_rest(s)) {
        const auto tick = data_.constants().regen_tick_ms;
        s.next_tick_ms += ((now - s.next_tick_ms) / tick + 1) * tick;
        s.last_continuous_ms = now;
        s.was_in_combat = in_combat(unit, s);
        return;
    }
    while (s.next_tick_ms <= now) {
        advance_continuous(s, s.next_tick_ms);
        apply_tick(unit, s, s.next_tick_ms);
        s.next_tick_ms += data_.constants().regen_tick_ms;
    }
    advance_continuous(s, now);
}

// R12, R13: energy and focus come back continuously, in and out of combat.
void UnitStatsService::advance_continuous(StatsState& s, std::uint64_t until_ms) {
    if (until_ms <= s.last_continuous_ms) return;
    const auto& info = power_info(s);
    if (info.mode == RegenMode::continuous && s.health > 0 && s.power < s.max_power) {
        double mult = 1.0;
        if (s.power_type == PowerType::energy || s.power_type == PowerType::focus) {
            // power_regen_mult is per class (monk 1.1): only players have it.
            mult = s.power_regen_mult;
        }
        const double gained = info.regen_per_second * mult * static_cast<double>(until_ms - s.last_continuous_ms) / 1000.0;
        s.power = std::min<double>(s.power + gained, s.max_power);
    }
    s.last_continuous_ms = until_ms;
}

// One 2 s tick at time t (R9, R10, R11, R14).
void UnitStatsService::apply_tick(Entity& unit, StatsState& s, std::uint64_t t) {
    const auto& c = data_.constants();
    const bool combat = in_combat(unit, s);
    if (s.was_in_combat && !combat) s.out_of_combat_since_ms = t;
    s.was_in_combat = combat;
    if (combat && s.sitting) stand(unit, s, true);
    if (s.health == 0) return;

    const bool sitting_bonus = s.sitting && !combat && s.sitting_since_ms + c.regen_tick_ms <= t;
    const double sit_mult = sitting_bonus ? c.sitting_regen_mult : 1.0;

    if (!combat && s.health < s.max_health) {
        const auto gained = floor_u32(health_tick_amount(unit, s) * sit_mult);
        s.health = std::min(s.health + gained, s.max_health);
        metrics().increment("ooc_regen_ticks_total");
    }

    const auto& info = power_info(s);
    if (s.power_type == PowerType::mana && s.power < s.max_power) {
        const bool paused = s.last_mana_spend_ms && t < *s.last_mana_spend_ms + info.spend_pause_ms;
        double amount = mana_tick_amount(unit, s, false);
        if (!paused) amount += (mana_tick_amount(unit, s, true) - amount) * (combat ? 1.0 : sit_mult);
        if (s.creature && !combat && s.creature->regen_health) amount += s.max_power * c.creature_ooc_health_regen_pct / 100.0;
        amount *= s.power_regen_mult;
        s.power = std::min<double>(s.power + std::floor(amount + 1e-9), s.max_power);
    }
    if (info.decay_per_tick > 0 && !combat && t >= s.out_of_combat_since_ms + info.decay_delay_ms) {
        s.power = std::max(s.power - info.decay_per_tick, 0.0);
    }
    const auto& secondary = data_.secondary(s.secondary_type);
    if (s.secondary > 0 && !combat && t >= s.out_of_combat_since_ms + secondary.decay_delay_ms) {
        s.secondary -= std::min<std::uint32_t>(s.secondary, static_cast<std::uint32_t>(secondary.decay_per_tick));
    }
}

// ------------------------------------------------------ IUnitStats ---

std::uint32_t UnitStatsService::health(const Entity& unit) const { return mutable_state(unit).health; }
std::uint32_t UnitStatsService::max_health(const Entity& unit) const { return mutable_state(unit).max_health; }
bool UnitStatsService::is_alive(const Entity& unit) const { return health(unit) > 0; }

std::int32_t UnitStatsService::modify_health(Entity& unit, std::int32_t delta) {
    auto& s = state(unit);
    const auto old = static_cast<std::int64_t>(s.health);
    const auto value = std::clamp<std::int64_t>(old + delta, 0, s.max_health);
    s.health = static_cast<std::uint32_t>(value);
    if (value != old) s.send_now = true;
    return static_cast<std::int32_t>(value - old);
}

void UnitStatsService::set_health(Entity& unit, std::uint32_t value) {
    auto& s = state(unit);
    const auto clamped = std::min(value, s.max_health);
    if (clamped != s.health) s.send_now = true;
    s.health = clamped;
}

PowerType UnitStatsService::power_type(const Entity& unit) const { return mutable_state(unit).power_type; }
std::uint32_t UnitStatsService::power(const Entity& unit) const { return floor_u32(mutable_state(unit).power); }
std::uint32_t UnitStatsService::max_power(const Entity& unit) const { return mutable_state(unit).max_power; }

std::uint32_t UnitStatsService::base_power(const Entity& unit) const {
    const auto& s = mutable_state(unit);
    return s.power_type == PowerType::mana ? s.base_mana : s.max_power;
}

std::int32_t UnitStatsService::modify_power(Entity& unit, std::int32_t delta) {
    auto& s = state(unit);
    if (s.power_type == PowerType::none || delta == 0) return 0;
    const auto before = floor_u32(s.power);
    s.power = std::clamp<double>(s.power + delta, 0, s.max_power);
    const auto applied = static_cast<std::int32_t>(static_cast<std::int64_t>(floor_u32(s.power)) - before);
    if (applied != 0) s.send_now = true;
    if (applied < 0) {
        if (s.power_type == PowerType::mana) s.last_mana_spend_ms = world_.now_ms();
        metrics().increment(std::string("power_spent_total.") + power_code(s.power_type), static_cast<std::uint64_t>(-applied));
    }
    return applied;
}

std::uint32_t UnitStatsService::stat(const Entity& unit, Stat which) const {
    return static_cast<std::uint32_t>(mutable_state(unit).total[static_cast<std::size_t>(which)]);
}

std::uint32_t UnitStatsService::armor(const Entity& unit) const { return mutable_state(unit).armor; }

void UnitStatsService::recalculate(Entity& unit) { recalculate(unit, "api"); }

// Decision 3 and the anti-cheat rule: current health keeps its percentage and,
// in combat, never goes above the value it had.
void UnitStatsService::recalculate(Entity& unit, std::string_view trigger) {
    auto& s = state(unit);
    const auto started = std::chrono::steady_clock::now();
    const auto old_max_health = s.max_health, old_health = s.health, old_max_power = s.max_power;
    const double old_power = s.power;
    compute(unit, s);
    const bool combat = in_combat(unit, s);

    if (s.max_health != old_max_health && old_health > 0) {
        auto value = static_cast<std::uint32_t>(static_cast<std::uint64_t>(old_health) * s.max_health / old_max_health);
        if (combat) value = std::min(value, old_health);
        s.health = std::clamp<std::uint32_t>(value, 1, s.max_health);
    } else {
        s.health = std::min(old_health, s.max_health);
    }
    if (s.power_type == PowerType::mana && s.max_power != old_max_power && old_max_power > 0) {
        double value = std::floor(old_power * s.max_power / old_max_power);
        if (combat) value = std::min(value, old_power);
        s.power = std::min<double>(value, s.max_power);
    } else {
        s.power = std::min<double>(old_power, s.max_power);
    }
    s.secondary = std::min(s.secondary, s.secondary_max);
    s.send_now = true;

    const auto us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - started).count();
    metrics().increment("stats_recalc_total." + std::string(trigger));
    if (++recalc_count_ % 100 == 1) {  // sampled: 1 of every 100
        log::info("stats.recalculated", {{"guid", unit.guid().raw}, {"unit_level", level_of(unit)}, {"trigger", trigger}, {"duration_us", us}});
    }
    if (auto* player = dynamic_cast<Player*>(&unit)) world_.send_to(*player, unit_stats_packet(unit));
}

SecondaryPower UnitStatsService::secondary_power_type(const Entity& unit) const { return mutable_state(unit).secondary_type; }
std::uint32_t UnitStatsService::secondary_power(const Entity& unit) const { return mutable_state(unit).secondary; }

std::int32_t UnitStatsService::modify_secondary_power(Entity& unit, std::int32_t delta) {
    auto& s = state(unit);
    if (s.secondary_type == SecondaryPower::none) return 0;
    const auto old = static_cast<std::int64_t>(s.secondary);
    const auto value = std::clamp<std::int64_t>(old + delta, 0, s.secondary_max);
    s.secondary = static_cast<std::uint32_t>(value);
    if (value != old) s.send_now = true;
    return static_cast<std::int32_t>(value - old);
}

DerivedStats UnitStatsService::derived(const Entity& unit) const { return mutable_state(unit).derived; }

float UnitStatsService::rating_to_percent(const Entity& unit, CombatRating rating, std::int32_t points) const {
    return rating_percent(points, data_.points_per_percent(rating, level_of(unit)));
}

void UnitStatsService::init_creature(Creature& creature, std::uint8_t level, std::uint8_t rank, const CreatureStatMods& mods) {
    const auto table = data_.creature_level(level);
    const auto mult = data_.rank(rank);
    auto& s = creature.get_or_add<StatsState>();
    creature.level = level;
    CreatureBase base;
    base.health = std::max<std::uint32_t>(1, floor_u32(table.base_health * mods.health_mod * mult.health));
    base.mana = floor_u32(table.base_mana * mods.mana_mod * mult.mana);
    base.armor = floor_u32(table.base_armor * mods.armor_mod);
    base.attack_power = table.attack_power;
    base.regen_health = mods.regen_health;
    s.creature = base;
    s.restore.reset();
    initialize(creature, s, "creature");
}

void UnitStatsService::set_health_scale(Creature& creature, float scale) {
    auto& s = state(creature);
    if (s.health_scale == scale) return;
    const double fraction = static_cast<double>(s.health) / std::max<std::uint32_t>(s.max_health, 1);
    s.health_scale = scale;
    recalculate(creature, "group_size");
    if (fraction > 0) s.health = std::clamp(floor_u32(fraction * s.max_health + 0.5), 1u, s.max_health);
}

bool UnitStatsService::is_sitting(const Entity& unit) const { return mutable_state(unit).sitting; }

void UnitStatsService::stand_up(Entity& unit) {
    auto& s = state(unit);
    if (s.sitting) stand(unit, s, true);
}

void UnitStatsService::sit_down(Entity& unit) {
    auto& s = state(unit);
    if (s.sitting || s.health == 0) return;
    s.sitting = true;
    s.sitting_since_ms = world_.now_ms();
    broadcast(unit, stand_state_packet(unit, s));
}

void UnitStatsService::stand(Entity& unit, StatsState& s, bool notify) {
    s.sitting = false;
    if (notify) broadcast(unit, stand_state_packet(unit, s));
}

// ------------------------------------------------- events, handlers ---

void UnitStatsService::enter_world(Player& player) {
    auto& s = player.get_or_add<StatsState>();
    if (!s.initialized) {
        initialize(player, s, "login");
        world_.send_to(player, unit_stats_packet(player));
    } else {
        recalculate(player, "login");
    }
}

void UnitStatsService::on_level_up(Player& player) {
    recalculate(player, "level_up");
    auto& s = state(player);
    s.health = s.max_health;
    if (s.power_type == PowerType::mana || power_info(s).on_login == OnEvent::max) s.power = s.max_power;
    s.send_now = true;
}

void UnitStatsService::on_resurrect(Entity& unit) {
    auto& s = state(unit);
    switch (power_info(s).on_resurrect) {
        case OnEvent::zero: s.power = 0; break;
        case OnEvent::max: s.power = s.max_power; break;
        case OnEvent::keep: break;
    }
    if (data_.secondary(s.secondary_type).on_resurrect == OnEvent::zero) s.secondary = 0;
    s.send_now = true;
}

// R11: rage from auto attacks (attacker) and from damage taken (victim).
// Any hit also stands both units up.
void UnitStatsService::on_damage(const DamageDealt& event) {
    const auto& c = data_.constants();
    if (Entity* attacker = world_.find_entity(event.attacker)) {
        auto& s = state(*attacker);
        if (s.sitting) stand(*attacker, s, true);
        if (s.power_type == PowerType::rage && event.spell_id == 0) {
            const auto speed = s.derived.main_hand_speed_ms ? s.derived.main_hand_speed_ms : c.unarmed_speed_ms;
            modify_power(*attacker, rage_from_hit(speed, false, event.critical, c));
        }
    }
    if (Entity* victim = world_.find_entity(event.victim)) {
        auto& s = state(*victim);
        if (s.sitting) stand(*victim, s, true);
        if (s.power_type == PowerType::rage) modify_power(*victim, rage_from_damage_taken(event.amount, s.max_health, c));
    }
}

void UnitStatsService::set_combat(Entity& unit, bool fighting) {
    auto& s = state(unit);
    s.combat_flag = fighting;
    if (fighting) {
        s.was_in_combat = true;
        if (s.sitting) stand(unit, s, true);
    } else {
        s.was_in_combat = false;
        s.out_of_combat_since_ms = world_.now_ms();
    }
}

bool UnitStatsService::request_stand_state(Player& player, StandState wanted) {
    auto& s = state(player);
    const auto now = world_.now_ms();
    if (now >= s.stand_window_start_ms + 1000) {
        s.stand_window_start_ms = now;
        s.stand_changes_in_window = 0;
    }
    const bool sit = wanted == StandState::STAND_STATE_SIT;
    bool ok = ++s.stand_changes_in_window <= data_.constants().stand_changes_per_second;
    if (ok && sit) ok = s.health > 0 && !in_combat(player, s);
    if (!ok) {
        metrics().increment("stand_state.rejected");
        world_.send_to(player, stand_state_packet(player, s));
        return false;
    }
    if (sit != s.sitting) {
        s.sitting = sit;
        if (sit) s.sitting_since_ms = now;
        broadcast(player, stand_state_packet(player, s));
    }
    return true;
}

bool UnitStatsService::allow_stats_request(Player& player) {
    auto& s = state(player);
    const auto now = world_.now_ms();
    if (s.last_stats_request_ms && now < *s.last_stats_request_ms + 1000) return false;
    s.last_stats_request_ms = now;
    return true;
}

// R16: spends and damage go out in the tick they happen; regeneration at most
// once per regen tick.
void UnitStatsService::update() {
    const auto now = world_.now_ms();
    auto visit = [&](Entity& unit) {
        auto& s = state(unit);
        const auto power_now = floor_u32(s.power);
        const bool changed = !s.ever_sent || s.health != s.sent_health || s.max_health != s.sent_max_health ||
                             power_now != s.sent_power || s.max_power != s.sent_max_power || s.secondary != s.sent_secondary;
        if (!changed) {
            s.send_now = false;
            return;
        }
        if (!s.send_now && s.ever_sent && now < s.last_sent_ms + data_.constants().regen_tick_ms) return;
        broadcast(unit, unit_health_packet(unit, s));
        s.ever_sent = true;
        s.send_now = false;
        s.last_sent_ms = now;
        s.sent_health = s.health;
        s.sent_max_health = s.max_health;
        s.sent_power = power_now;
        s.sent_max_power = s.max_power;
        s.sent_secondary = s.secondary;
    };
    world_.for_each_player([&](Player& p) { visit(p); });
    std::vector<ObjectGuid> visiting;
    visiting.swap(active_);
    metrics().increment("stats.creatures_visited", visiting.size());
    for (const auto guid : visiting) {
        Creature* creature = world_.find_creature(guid);
        if (!creature) continue;
        visit(*creature);
        auto& s = *creature->get<StatsState>();
        const bool told = s.ever_sent && s.health == s.sent_health && s.max_health == s.sent_max_health &&
                          floor_u32(s.power) == s.sent_power && s.max_power == s.sent_max_power;
        if (told && at_rest(s) && !in_combat(*creature, s)) s.listed = false;
        else active_.push_back(guid);
    }
}

void UnitStatsService::broadcast(const Entity& unit, const Packet& packet) {
    if (auto* visibility = world_.services().get<IVisibility>()) {
        visibility->send_to_nearby(unit, packet, true);
    } else if (const auto* player = dynamic_cast<const Player*>(&unit)) {
        world_.send_to(*player, packet);
    }
}

// ----------------------------------------------------------- packets ---

Packet UnitStatsService::unit_stats_packet(Entity& unit) {
    const auto& s = state(unit);
    const auto& d = s.derived;
    ByteBuffer b;
    b.write_u8(static_cast<std::uint8_t>(s.power_type));
    b.write_u8(static_cast<std::uint8_t>(s.secondary_type));
    b.write_u8(5);
    for (std::size_t i = 0; i < 5; ++i) {
        b.write_u32(static_cast<std::uint32_t>(std::max(s.base[i], 0)));
        b.write_u32(static_cast<std::uint32_t>(s.total[i]));
    }
    b.write_u32(s.max_health);
    b.write_u32(s.max_power);
    b.write_u32(s.armor);
    b.write_u32(d.attack_power);
    b.write_u32(d.ranged_attack_power);
    b.write_u32(d.spell_power);
    b.write_f32(d.crit_melee);
    b.write_f32(d.crit_ranged);
    b.write_f32(d.crit_spell);
    b.write_f32(d.dodge);
    b.write_f32(d.parry);
    b.write_f32(d.block);
    b.write_u32(d.block_value);
    b.write_f32(d.haste);
    b.write_f32(d.hit_melee);
    b.write_f32(d.hit_spell);
    b.write_u32(d.mana_per_5);
    b.write_u8(static_cast<std::uint8_t>(d.resistances.size()));
    for (auto r : d.resistances) b.write_i32(r);
    return {Opcode::SMSG_UNIT_STATS, std::move(b)};
}

Packet UnitStatsService::unit_health_packet(const Entity& unit, const StatsState& s) const {
    ByteBuffer b;
    b.write_u64(unit.guid().raw);
    b.write_u32(s.health);
    b.write_u32(s.max_health);
    b.write_u8(static_cast<std::uint8_t>(s.power_type));
    b.write_u32(floor_u32(s.power));
    b.write_u32(s.max_power);
    b.write_u8(static_cast<std::uint8_t>(s.secondary));
    return {Opcode::SMSG_UNIT_HEALTH, std::move(b)};
}

Packet UnitStatsService::stand_state_packet(const Entity& unit, const StatsState& s) const {
    ByteBuffer b;
    b.write_u64(unit.guid().raw);
    b.write_u8(static_cast<std::uint8_t>(s.sitting ? StandState::STAND_STATE_SIT : StandState::STAND_STATE_STAND));
    return {Opcode::SMSG_STAND_STATE_UPDATE, std::move(b)};
}

// The view of the derived values that 05 (combat) uses for its attack table.
UnitCombatChances UnitStatsService::combat_chances(const Entity& unit) const {
    const DerivedStats d = derived(unit);
    UnitCombatChances c;
    c.attack_power = static_cast<float>(d.attack_power);
    c.ranged_attack_power = static_cast<float>(d.ranged_attack_power);
    c.crit_pct = d.crit_melee;
    c.hit_pct = d.hit_melee;
    c.dodge_pct = d.dodge;
    c.parry_pct = d.parry;
    c.block_pct = d.block;
    c.block_value = static_cast<float>(d.block_value);
    c.haste_pct = d.haste;
    return c;
}

}  // namespace tf::s03
