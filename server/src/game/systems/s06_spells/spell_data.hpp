// Spells as data (docs/sistemas/06-habilidades-talentos-y-auras.md, decision 1).
//
// Like Spell.dbc + spell_dbc in the WoW emulators, but in readable JSON under
// server/data/s06_spells/: every class ability, racial, talent and creature
// ability is a SpellTemplate with up to 3 SpellEffects. Times are in
// milliseconds and ranges in tiles, directly (no index tables).
#pragma once

#include "game/core/contracts/s03_stats.hpp"
#include "game/core/game_events.hpp"

#include <nlohmann/json.hpp>

#include <array>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace tf::spells {

enum class EffectType : std::uint8_t {
    none = 0,
    school_damage,   // base points of the spell school
    weapon_damage,   // physical (v0.1: base points + strength coefficient)
    heal,
    apply_aura,
    energize,        // gives power (misc: power type)
    add_secondary,   // Ventaja / Temple (combo points)
    spend_secondary, // finisher: the damage effects multiply by the points spent
    interrupt,       // stops the target's cast and locks its school
    dispel,          // removes `base_points` auras of the dispel types
    dispel_mechanic, // removes every aura with one of the mechanics (racials)
    threat,
    taunt,
    charge,          // moves the caster next to the target
    leap,            // moves the caster forward `base_points` tiles
    resurrect,       // base points = % of health
    summon,          // v0.2: validate() refuses it
    learn_spell,
    trigger_spell,
    script,          // named hook; validate() refuses it
};

enum class AuraType : std::uint8_t {
    none = 0,
    periodic_damage, periodic_heal, periodic_energize, periodic_leech,
    mod_stat, mod_stat_pct, mod_armor_pct, mod_resistance, mod_damage_done_pct, mod_damage_taken_pct,
    mod_healing_done_pct, mod_attack_power, mod_spell_power, mod_crit_pct, mod_haste_pct, mod_speed_pct,
    mod_threat_pct, mod_power_regen_pct, mod_max_health, mod_power_cost_pct,
    absorb, school_immunity, mechanic_immunity, damage_reflect_flat,
    stun, root, silence, fear, sleep, incapacitate, pacify,
    stealth, invisibility, detect_stealth, stance, proc_trigger_spell, cheat_death,
    dummy,  // no effect by itself: a marker other rules or systems look for (Alma agotada, Buen precio)
};

enum class EffectTarget : std::uint8_t {
    target = 0, caster, area_around_caster, area_around_target, area_at_point, cone, party_in_radius, chain,
};

enum class TargetType : std::uint8_t { self = 0, enemy, ally, any_unit, point, dead_ally };

enum class DispelType : std::uint8_t { none = 0, magic, curse, poison, plague };

enum class Mechanic : std::uint8_t { none = 0, stun, root, fear, incapacitate, silence, slow, sleep };

// Diminishing returns categories (decision 8): sleep counts as incapacitate.
enum class DrCategory : std::uint8_t { none = 0, stun, root, fear, incapacitate, silence };

// spell_template.attributes
enum Attribute : std::uint32_t {
    attr_passive = 1u << 0,
    attr_hidden = 1u << 1,
    attr_cancellable = 1u << 2,
    attr_not_in_combat = 1u << 3,
    attr_usable_while_controlled = 1u << 4,
    attr_cast_while_moving = 1u << 5,
    attr_no_pushback = 1u << 6,
    attr_ignore_armor = 1u << 7,
    attr_persists_through_death = 1u << 8,
    attr_negative = 1u << 9,
    attr_breaks_stealth = 1u << 10,
    attr_physical = 1u << 11,  // a "physical ability": silence does not block it
    attr_item = 1u << 12,      // what an item does (09): it never crits nor sets off CAST procs
    attr_sitting = 1u << 13,   // eating and drinking: sits the caster down, and the aura ends on standing up
};

// spell_template.interrupt_flags (what cancels the cast)
enum InterruptFlag : std::uint32_t { interrupt_on_move = 1u << 0, interrupt_on_pushback = 1u << 1, interrupt_on_interrupt = 1u << 2 };

// spell_template.aura_interrupt_flags (what removes the aura)
enum AuraInterruptFlag : std::uint32_t {
    aura_interrupt_on_damage = 1u << 0,   // receiving damage
    aura_interrupt_on_attack = 1u << 1,   // dealing damage
    aura_interrupt_on_cast = 1u << 2,     // casting a spell
    aura_interrupt_on_move = 1u << 3,
    aura_interrupt_on_combat = 1u << 4,
};

// PROC_TRIGGER_SPELL: what sets it off. Always about the owner of the aura.
enum class ProcEvent : std::uint8_t {
    hit = 0,    // it deals damage (ticks only count when proc_spell_id names their spell)
    swing,      // one of its automatic attacks deals damage
    hit_taken,  // it takes damage from someone else (ticks do not count)
    cast,       // it finishes a spell
    kill,       // it gives the killing blow
};

struct SpellEffect {
    EffectType type = EffectType::none;
    AuraType aura = AuraType::none;
    std::int32_t base_points = 0;
    std::int32_t die_sides = 0;
    float points_per_level = 0.0f;
    float ap_coef = 0.0f;  // v0.1: times the caster's strength
    float sp_coef = 0.0f;  // times intellect + the spell power of gear and auras
    float attack_power_coef = 0.0f;  // times the attack power (ranged for hunters)
    bool pct_of_max_health = false;  // points are % of the target's max health
    std::uint32_t period_ms = 0;
    EffectTarget target = EffectTarget::target;
    float radius = 0.0f;
    std::uint8_t max_targets = 0;  // 0 = no limit
    std::int32_t misc = 0;  // stat, power type, dispel mask, mechanic mask (by type)
    std::uint32_t trigger_spell_id = 0;
    // PROC_TRIGGER_SPELL
    ProcEvent proc_on = ProcEvent::hit;
    std::uint8_t proc_chance_pct = 100;
    std::uint32_t proc_cooldown_ms = 0;
    std::uint32_t proc_spell_id = 0;  // only with this spell; 0 = any
};

struct SpellTemplate {
    std::uint32_t spell_id = 0;
    std::uint8_t class_id = 0;  // 0 = none (racials, creatures)
    std::uint8_t race_id = 0;   // racial abilities
    std::uint32_t spell_family = 0;
    DamageSchool school = DamageSchool::physical;
    std::uint8_t spell_level = 1;
    std::uint8_t max_level = 60;
    PowerType power_type = PowerType::none;
    std::uint32_t power_cost = 0;
    std::uint8_t power_cost_pct = 0;  // % of the caster's base power (for mana, that of the class and level)
    std::uint8_t health_cost_pct = 0;
    std::uint8_t secondary_cost = 0;
    std::uint32_t cast_time_ms = 0;
    std::uint32_t gcd_ms = 1500;
    std::uint32_t cooldown_ms = 0;
    std::uint32_t category_id = 0;
    std::uint32_t category_cooldown_ms = 0;
    float range = 0.0f;  // tiles, edge to edge; 0 = self
    float min_range = 0.0f;
    bool requires_behind = false;
    bool requires_stealth = false;
    std::uint8_t requires_target_health_below_pct = 0;
    std::uint32_t excluded_target_aura = 0;  // e.g. Alma agotada blocks Palabra de amparo
    TargetType target_type = TargetType::self;
    std::uint32_t interrupt_flags = interrupt_on_move | interrupt_on_interrupt;  // default when the JSON omits it
    std::uint32_t attributes = 0;
    DispelType dispel = DispelType::none;
    Mechanic mechanic = Mechanic::none;
    std::uint32_t duration_ms = 0;  // auras; 0 = until removed
    std::uint8_t max_stacks = 1;
    std::string exclusive_group;
    std::uint32_t aura_interrupt_flags = 0;
    std::uint8_t proc_charges = 0;  // DAMAGE_REFLECT_FLAT and PROC_TRIGGER_SPELL: times before it fades (0 = unlimited)
    bool learn_on_create = false;  // spell_learn_on_create
    std::vector<SpellEffect> effects;  // 1-3

    bool has(Attribute a) const { return (attributes & a) != 0; }
    bool is_negative() const { return has(attr_negative); }
    bool has_aura_effect() const;
    bool is_periodic() const;
};

struct TrainerSpell {
    std::uint32_t spell_id = 0;
    std::uint32_t cost_copper = 0;
    std::uint8_t required_level = 1;
};

struct Trainer {
    std::uint32_t trainer_id = 0;
    std::uint8_t class_id = 0;
    std::vector<TrainerSpell> spells;
};

struct TalentOption {
    std::uint8_t class_id = 0;
    std::uint8_t row = 0;     // 0-5
    std::uint8_t column = 0;  // 0-2
    std::uint32_t spell_id = 0;
};

constexpr std::size_t kTalentRows = 6;
constexpr std::size_t kTalentColumns = 3;
constexpr std::size_t kMaxEffects = 3;

// All the spell content, read-only after loading.
class SpellBook {
public:
    // Parses one spells file ({"spells": [...], "talents": [...]}) into this book.
    // Problems go to `errors` as "spell <id>: <problem>".
    void add_file(const nlohmann::json& file, std::vector<std::string>& errors);
    void add_trainers(const nlohmann::json& file, std::vector<std::string>& errors);
    // R2: references, values and TRIGGER_SPELL cycles. Returns the problems.
    std::vector<std::string> validate() const;

    const SpellTemplate* find(std::uint32_t spell_id) const;
    const Trainer* trainer(std::uint32_t trainer_id) const;
    // What this trainer teaches to that class: its own list or, for a trainer of
    // every class (class_id 0), the class list. nullptr = nothing for that class.
    const Trainer* trainer(std::uint32_t trainer_id, std::uint8_t class_id) const;
    const TalentOption* talent(std::uint8_t class_id, std::uint8_t row, std::uint8_t column) const;
    // Spells a new character of this class and race starts with (R6).
    std::vector<std::uint32_t> learn_on_create(std::uint8_t class_id, std::uint8_t race_id) const;
    std::size_t size() const { return spells_.size(); }
    const std::map<std::uint32_t, SpellTemplate>& all() const { return spells_; }
    const std::vector<TalentOption>& talents() const { return talents_; }

    void add(SpellTemplate spell) { spells_[spell.spell_id] = std::move(spell); }

private:
    std::map<std::uint32_t, SpellTemplate> spells_;
    std::map<std::uint32_t, Trainer> trainers_;
    std::vector<TalentOption> talents_;
};

DrCategory dr_category(Mechanic mechanic);
bool is_control_aura(AuraType type);

}  // namespace tf::spells
