#include "game/systems/s06_spells/spell_data.hpp"

#include <algorithm>
#include <functional>
#include <set>
#include <string_view>
#include <tuple>

namespace tf::spells {

namespace {

using nlohmann::json;

// Name tables: the JSON uses the upper-case names of the spec.
template <class E>
struct Named {
    std::string_view name;
    E value;
};

constexpr Named<EffectType> kEffects[] = {
    {"SCHOOL_DAMAGE", EffectType::school_damage}, {"WEAPON_DAMAGE", EffectType::weapon_damage},
    {"HEAL", EffectType::heal}, {"APPLY_AURA", EffectType::apply_aura}, {"ENERGIZE", EffectType::energize},
    {"ADD_SECONDARY", EffectType::add_secondary}, {"SPEND_SECONDARY", EffectType::spend_secondary},
    {"INTERRUPT", EffectType::interrupt}, {"DISPEL", EffectType::dispel}, {"DISPEL_MECHANIC", EffectType::dispel_mechanic},
    {"THREAT", EffectType::threat}, {"TAUNT", EffectType::taunt}, {"CHARGE", EffectType::charge}, {"LEAP", EffectType::leap},
    {"RESURRECT", EffectType::resurrect}, {"SUMMON", EffectType::summon}, {"LEARN_SPELL", EffectType::learn_spell},
    {"TRIGGER_SPELL", EffectType::trigger_spell}, {"SCRIPT", EffectType::script},
};

constexpr Named<AuraType> kAuras[] = {
    {"PERIODIC_DAMAGE", AuraType::periodic_damage}, {"PERIODIC_HEAL", AuraType::periodic_heal},
    {"PERIODIC_ENERGIZE", AuraType::periodic_energize}, {"PERIODIC_LEECH", AuraType::periodic_leech},
    {"MOD_STAT", AuraType::mod_stat}, {"MOD_STAT_PCT", AuraType::mod_stat_pct}, {"MOD_ARMOR_PCT", AuraType::mod_armor_pct},
    {"MOD_RESISTANCE", AuraType::mod_resistance}, {"MOD_DAMAGE_DONE_PCT", AuraType::mod_damage_done_pct},
    {"MOD_DAMAGE_TAKEN_PCT", AuraType::mod_damage_taken_pct}, {"MOD_HEALING_DONE_PCT", AuraType::mod_healing_done_pct},
    {"MOD_ATTACK_POWER", AuraType::mod_attack_power}, {"MOD_SPELL_POWER", AuraType::mod_spell_power},
    {"MOD_CRIT_PCT", AuraType::mod_crit_pct}, {"MOD_HASTE_PCT", AuraType::mod_haste_pct},
    {"MOD_SPEED_PCT", AuraType::mod_speed_pct}, {"MOD_THREAT_PCT", AuraType::mod_threat_pct},
    {"MOD_POWER_REGEN_PCT", AuraType::mod_power_regen_pct}, {"MOD_MAX_HEALTH", AuraType::mod_max_health},
    {"MOD_POWER_COST_PCT", AuraType::mod_power_cost_pct}, {"ABSORB", AuraType::absorb},
    {"SCHOOL_IMMUNITY", AuraType::school_immunity}, {"MECHANIC_IMMUNITY", AuraType::mechanic_immunity},
    {"DAMAGE_REFLECT_FLAT", AuraType::damage_reflect_flat}, {"STUN", AuraType::stun}, {"ROOT", AuraType::root},
    {"SILENCE", AuraType::silence}, {"FEAR", AuraType::fear}, {"SLEEP", AuraType::sleep},
    {"INCAPACITATE", AuraType::incapacitate}, {"PACIFY", AuraType::pacify}, {"STEALTH", AuraType::stealth},
    {"INVISIBILITY", AuraType::invisibility}, {"DETECT_STEALTH", AuraType::detect_stealth}, {"STANCE", AuraType::stance},
    {"PROC_TRIGGER_SPELL", AuraType::proc_trigger_spell}, {"CHEAT_DEATH", AuraType::cheat_death},
    {"DUMMY", AuraType::dummy},
};

// What the parser knows but nobody does yet. A spell that names one would fail in
// silence, so validate() stops the server instead.
template <class E, std::size_t N>
std::string_view name_of(E value, const Named<E> (&table)[N]) {
    for (const auto& entry : table) {
        if (entry.value == value) return entry.name;
    }
    return "?";
}

bool not_done(EffectType type) { return type == EffectType::summon || type == EffectType::script; }
bool not_done(AuraType type) { return type == AuraType::stance || type == AuraType::detect_stealth; }

constexpr Named<EffectTarget> kEffectTargets[] = {
    {"TARGET", EffectTarget::target}, {"CASTER", EffectTarget::caster},
    {"AREA_AROUND_CASTER", EffectTarget::area_around_caster}, {"AREA_AROUND_TARGET", EffectTarget::area_around_target},
    {"AREA_AT_POINT", EffectTarget::area_at_point}, {"CONE", EffectTarget::cone},
    {"PARTY_IN_RADIUS", EffectTarget::party_in_radius}, {"CHAIN", EffectTarget::chain},
};

constexpr Named<TargetType> kTargetTypes[] = {
    {"SELF", TargetType::self}, {"ENEMY", TargetType::enemy}, {"ALLY", TargetType::ally},
    {"ANY_UNIT", TargetType::any_unit}, {"POINT", TargetType::point}, {"DEAD_ALLY", TargetType::dead_ally},
};

constexpr Named<DispelType> kDispels[] = {
    {"NONE", DispelType::none}, {"MAGIC", DispelType::magic}, {"CURSE", DispelType::curse},
    {"POISON", DispelType::poison}, {"PLAGUE", DispelType::plague},
};

constexpr Named<Mechanic> kMechanics[] = {
    {"NONE", Mechanic::none}, {"STUN", Mechanic::stun}, {"ROOT", Mechanic::root}, {"FEAR", Mechanic::fear},
    {"INCAPACITATE", Mechanic::incapacitate}, {"SILENCE", Mechanic::silence}, {"SLOW", Mechanic::slow},
    {"SLEEP", Mechanic::sleep},
};

constexpr Named<DamageSchool> kSchools[] = {
    {"PHYSICAL", DamageSchool::physical}, {"HOLY", DamageSchool::holy}, {"FIRE", DamageSchool::fire},
    {"NATURE", DamageSchool::nature}, {"FROST", DamageSchool::frost}, {"SHADOW", DamageSchool::shadow},
    {"VEIL", DamageSchool::arcane},  // "Velo" in 05 = arcane in the shared enum
};

constexpr Named<PowerType> kPowers[] = {
    {"NONE", PowerType::none}, {"MANA", PowerType::mana}, {"RAGE", PowerType::rage},
    {"ENERGY", PowerType::energy}, {"FOCUS", PowerType::focus},
};

constexpr Named<Stat> kStats[] = {
    {"STRENGTH", Stat::strength}, {"AGILITY", Stat::agility}, {"STAMINA", Stat::stamina},
    {"INTELLECT", Stat::intellect}, {"SPIRIT", Stat::spirit},
};

constexpr Named<Attribute> kAttributes[] = {
    {"PASSIVE", attr_passive}, {"HIDDEN", attr_hidden}, {"CANCELLABLE", attr_cancellable},
    {"NOT_IN_COMBAT", attr_not_in_combat}, {"USABLE_WHILE_CONTROLLED", attr_usable_while_controlled},
    {"CAST_WHILE_MOVING", attr_cast_while_moving}, {"NO_PUSHBACK", attr_no_pushback},
    {"IGNORE_ARMOR", attr_ignore_armor}, {"PERSISTS_THROUGH_DEATH", attr_persists_through_death},
    {"NEGATIVE", attr_negative}, {"BREAKS_STEALTH", attr_breaks_stealth}, {"PHYSICAL", attr_physical},
    {"ITEM", attr_item}, {"SITTING", attr_sitting},
};

constexpr Named<InterruptFlag> kInterruptFlags[] = {
    {"ON_MOVE", interrupt_on_move}, {"ON_PUSHBACK", interrupt_on_pushback}, {"ON_INTERRUPT", interrupt_on_interrupt},
};

constexpr Named<AuraInterruptFlag> kAuraInterruptFlags[] = {
    {"ON_DAMAGE", aura_interrupt_on_damage}, {"ON_ATTACK", aura_interrupt_on_attack}, {"ON_CAST", aura_interrupt_on_cast},
    {"ON_MOVE", aura_interrupt_on_move}, {"ON_COMBAT", aura_interrupt_on_combat},
};

constexpr Named<ProcEvent> kProcEvents[] = {
    {"HIT", ProcEvent::hit}, {"SWING", ProcEvent::swing}, {"HIT_TAKEN", ProcEvent::hit_taken},
    {"CAST", ProcEvent::cast}, {"KILL", ProcEvent::kill},
};

class Parser {
public:
    Parser(std::uint32_t spell_id, std::vector<std::string>& errors) : spell_id_(spell_id), errors_(errors) {}

    template <class E, std::size_t N>
    E name(const json& value, const Named<E> (&table)[N], const char* what) {
        if (!value.is_string()) {
            error(std::string(what) + " must be a string");
            return table[0].value;
        }
        const auto text = value.get<std::string>();
        for (const auto& entry : table) {
            if (entry.name == text) return entry.value;
        }
        error(std::string("unknown ") + what + " '" + text + "'");
        return table[0].value;
    }

    // A list of names OR'ed together (attributes, flags).
    template <class E, std::size_t N>
    std::uint32_t mask(const json& value, const Named<E> (&table)[N], const char* what) {
        std::uint32_t out = 0;
        if (!value.is_array()) {
            error(std::string(what) + " must be a list");
            return 0;
        }
        for (const auto& item : value) out |= static_cast<std::uint32_t>(name(item, table, what));
        return out;
    }

    void error(const std::string& problem) { errors_.push_back("spell " + std::to_string(spell_id_) + ": " + problem); }

private:
    std::uint32_t spell_id_;
    std::vector<std::string>& errors_;
};

template <class T>
T number(const json& object, const char* key, T fallback) {
    auto it = object.find(key);
    return it != object.end() && it->is_number() ? it->get<T>() : fallback;
}

SpellEffect parse_effect(const json& e, Parser& p) {
    SpellEffect effect;
    effect.type = p.name(e.value("type", json("")), kEffects, "effect type");
    if (e.contains("aura")) effect.aura = p.name(e["aura"], kAuras, "aura type");
    effect.base_points = number<std::int32_t>(e, "base_points", 0);
    effect.die_sides = number<std::int32_t>(e, "die_sides", 0);
    effect.points_per_level = number<float>(e, "points_per_level", 0.0f);
    effect.ap_coef = number<float>(e, "ap_coef", 0.0f);
    effect.sp_coef = number<float>(e, "sp_coef", 0.0f);
    effect.attack_power_coef = number<float>(e, "attack_power_coef", 0.0f);
    effect.pct_of_max_health = e.value("pct_of_max_health", false);
    effect.period_ms = number<std::uint32_t>(e, "period_ms", 0);
    if (e.contains("target")) effect.target = p.name(e["target"], kEffectTargets, "effect target");
    effect.radius = number<float>(e, "radius", 0.0f);
    effect.max_targets = number<std::uint8_t>(e, "max_targets", 0);
    effect.trigger_spell_id = number<std::uint32_t>(e, "trigger_spell_id", 0);
    if (e.contains("proc_on")) effect.proc_on = p.name(e["proc_on"], kProcEvents, "proc event");
    effect.proc_chance_pct = number<std::uint8_t>(e, "proc_chance_pct", 100);
    effect.proc_cooldown_ms = number<std::uint32_t>(e, "proc_cooldown_ms", 0);
    effect.proc_spell_id = number<std::uint32_t>(e, "proc_spell_id", 0);
    // misc, by meaning (readable names instead of raw numbers):
    if (e.contains("stat")) effect.misc = static_cast<std::int32_t>(p.name(e["stat"], kStats, "stat"));
    // Codes of 03 (stat_mod in s03_stats.hpp: armor, attack power...) for MOD_STAT.
    if (e.contains("stat_mod")) effect.misc = number<std::int32_t>(e, "stat_mod", 0);
    if (e.contains("power")) effect.misc = static_cast<std::int32_t>(p.name(e["power"], kPowers, "power"));
    if (e.contains("dispel")) {
        std::int32_t m = 0;
        for (const auto& d : e["dispel"]) m |= 1 << static_cast<int>(p.name(d, kDispels, "dispel type"));
        effect.misc = m;
    }
    if (e.contains("mechanics")) {
        std::int32_t m = 0;
        for (const auto& d : e["mechanics"]) m |= 1 << static_cast<int>(p.name(d, kMechanics, "mechanic"));
        effect.misc = m;
    }
    if (e.contains("school")) effect.misc = static_cast<std::int32_t>(p.name(e["school"], kSchools, "school"));
    return effect;
}

}  // namespace

bool SpellTemplate::has_aura_effect() const {
    return std::any_of(effects.begin(), effects.end(), [](const SpellEffect& e) { return e.type == EffectType::apply_aura; });
}

bool SpellTemplate::is_periodic() const {
    return std::any_of(effects.begin(), effects.end(), [](const SpellEffect& e) { return e.period_ms > 0; });
}

void SpellBook::add_file(const json& file, std::vector<std::string>& errors) {
    for (const auto& s : file.value("spells", json::array())) {
        SpellTemplate spell;
        spell.spell_id = number<std::uint32_t>(s, "spell_id", 0);
        Parser p(spell.spell_id, errors);
        if (spell.spell_id == 0) {
            p.error("missing spell_id");
            continue;
        }
        if (spells_.contains(spell.spell_id)) p.error("duplicated spell_id");
        spell.class_id = number<std::uint8_t>(s, "class_id", 0);
        spell.race_id = number<std::uint8_t>(s, "race_id", 0);
        spell.spell_family = number<std::uint32_t>(s, "spell_family", 0);
        if (s.contains("school")) spell.school = p.name(s["school"], kSchools, "school");
        spell.spell_level = number<std::uint8_t>(s, "spell_level", 1);
        spell.max_level = number<std::uint8_t>(s, "max_level", 60);
        if (s.contains("power_type")) spell.power_type = p.name(s["power_type"], kPowers, "power type");
        spell.power_cost = number<std::uint32_t>(s, "power_cost", 0);
        spell.power_cost_pct = number<std::uint8_t>(s, "power_cost_pct", 0);
        spell.health_cost_pct = number<std::uint8_t>(s, "health_cost_pct", 0);
        spell.secondary_cost = number<std::uint8_t>(s, "secondary_cost", 0);
        spell.cast_time_ms = number<std::uint32_t>(s, "cast_time_ms", 0);
        spell.gcd_ms = number<std::uint32_t>(s, "gcd_ms", 1500);
        spell.cooldown_ms = number<std::uint32_t>(s, "cooldown_ms", 0);
        spell.category_id = number<std::uint32_t>(s, "category_id", 0);
        spell.category_cooldown_ms = number<std::uint32_t>(s, "category_cooldown_ms", 0);
        spell.range = number<float>(s, "range", 0.0f);
        spell.min_range = number<float>(s, "min_range", 0.0f);
        spell.requires_behind = s.value("requires_behind", false);
        spell.requires_stealth = s.value("requires_stealth", false);
        spell.requires_target_health_below_pct = number<std::uint8_t>(s, "requires_target_health_below_pct", 0);
        spell.excluded_target_aura = number<std::uint32_t>(s, "excluded_target_aura", 0);
        if (s.contains("target_type")) spell.target_type = p.name(s["target_type"], kTargetTypes, "target type");
        if (s.contains("interrupt_flags")) spell.interrupt_flags = p.mask(s["interrupt_flags"], kInterruptFlags, "interrupt flag");
        if (s.contains("attributes")) spell.attributes = p.mask(s["attributes"], kAttributes, "attribute");
        if (s.contains("dispel_type")) spell.dispel = p.name(s["dispel_type"], kDispels, "dispel type");
        if (s.contains("mechanic")) spell.mechanic = p.name(s["mechanic"], kMechanics, "mechanic");
        spell.duration_ms = number<std::uint32_t>(s, "duration_ms", 0);
        spell.max_stacks = number<std::uint8_t>(s, "max_stacks", 1);
        spell.exclusive_group = s.value("exclusive_group", std::string());
        if (s.contains("aura_interrupt_flags"))
            spell.aura_interrupt_flags = p.mask(s["aura_interrupt_flags"], kAuraInterruptFlags, "aura interrupt flag");
        spell.learn_on_create = s.value("learn_on_create", false);
        spell.proc_charges = number<std::uint8_t>(s, "proc_charges", 0);
        for (const auto& e : s.value("effects", json::array())) spell.effects.push_back(parse_effect(e, p));
        spells_[spell.spell_id] = std::move(spell);
    }
    for (const auto& t : file.value("talents", json::array())) {
        TalentOption option;
        option.class_id = number<std::uint8_t>(t, "class_id", 0);
        option.row = number<std::uint8_t>(t, "row", 0);
        option.column = number<std::uint8_t>(t, "column", 0);
        option.spell_id = number<std::uint32_t>(t, "spell_id", 0);
        talents_.push_back(option);
    }
}

void SpellBook::add_trainers(const json& file, std::vector<std::string>& errors) {
    for (const auto& t : file.value("trainers", json::array())) {
        Trainer trainer;
        trainer.trainer_id = number<std::uint32_t>(t, "trainer_id", 0);
        trainer.class_id = number<std::uint8_t>(t, "class_id", 0);
        if (trainer.trainer_id == 0) {
            errors.push_back("trainer without trainer_id");
            continue;
        }
        for (const auto& s : t.value("spells", json::array())) {
            trainer.spells.push_back({number<std::uint32_t>(s, "spell_id", 0), number<std::uint32_t>(s, "cost_copper", 0),
                                      number<std::uint8_t>(s, "required_level", 1)});
        }
        trainers_[trainer.trainer_id] = std::move(trainer);
    }
}

std::vector<std::string> SpellBook::validate() const {
    std::vector<std::string> problems;
    auto bad = [&](std::uint32_t id, const std::string& what) { problems.push_back("spell " + std::to_string(id) + ": " + what); };

    for (const auto& [id, spell] : spells_) {
        if (spell.effects.empty() || spell.effects.size() > kMaxEffects) bad(id, "needs 1 to 3 effects");
        if (spell.max_level < spell.spell_level) bad(id, "max_level below spell_level");
        if (spell.max_stacks == 0) bad(id, "max_stacks must be at least 1");
        if (spell.excluded_target_aura && !find(spell.excluded_target_aura)) bad(id, "excluded_target_aura does not exist");
        if (spell.target_type != TargetType::self && spell.target_type != TargetType::point && spell.range <= 0.0f)
            bad(id, "a targeted spell needs a range");
        for (const auto& effect : spell.effects) {
            if (effect.type == EffectType::none) bad(id, "effect without type");
            if (not_done(effect.type)) bad(id, "the engine does not do " + std::string(name_of(effect.type, kEffects)));
            if (not_done(effect.aura)) bad(id, "the engine does not do " + std::string(name_of(effect.aura, kAuras)));
            if (effect.aura == AuraType::mod_resistance && (effect.misc < 1 || effect.misc > static_cast<std::int32_t>(kMagicSchoolCount)))
                bad(id, "MOD_RESISTANCE needs a magic school");
            if (effect.aura == AuraType::mod_stat_pct && (effect.misc < 0 || effect.misc > static_cast<std::int32_t>(Stat::spirit)))
                bad(id, "MOD_STAT_PCT needs a primary stat");
            if (effect.aura == AuraType::mechanic_immunity && effect.misc == 0) bad(id, "MECHANIC_IMMUNITY without mechanics");
            if (effect.type == EffectType::apply_aura && effect.aura == AuraType::none) bad(id, "APPLY_AURA without aura type");
            if (effect.type != EffectType::apply_aura && effect.aura != AuraType::none) bad(id, "aura type on a non-aura effect");
            // A proc or a CHEAT_DEATH without a spell only spends the aura ("your next hit does double").
            const bool spends_itself = effect.trigger_spell_id == 0 && (effect.aura == AuraType::cheat_death ||
                                       (effect.aura == AuraType::proc_trigger_spell && spell.proc_charges > 0));
            if ((effect.type == EffectType::trigger_spell || effect.type == EffectType::learn_spell || effect.aura == AuraType::cheat_death ||
                 effect.aura == AuraType::proc_trigger_spell) && !spends_itself && !find(effect.trigger_spell_id))
                bad(id, "trigger_spell_id " + std::to_string(effect.trigger_spell_id) + " does not exist");
            if (effect.proc_spell_id && !find(effect.proc_spell_id)) bad(id, "proc_spell_id " + std::to_string(effect.proc_spell_id) + " does not exist");
            const bool periodic = effect.aura == AuraType::periodic_damage || effect.aura == AuraType::periodic_heal ||
                                  effect.aura == AuraType::periodic_energize || effect.aura == AuraType::periodic_leech;
            if (periodic && effect.period_ms == 0) bad(id, "periodic aura without period_ms");
            if (periodic && spell.duration_ms == 0) bad(id, "periodic aura without duration_ms");
            const bool area = effect.target == EffectTarget::area_around_caster || effect.target == EffectTarget::area_around_target ||
                              effect.target == EffectTarget::area_at_point || effect.target == EffectTarget::party_in_radius;
            if (area && effect.radius <= 0.0f) bad(id, "area effect without radius");
        }
    }

    // TRIGGER_SPELL cycles (case 22): depth-first search over the trigger graph.
    std::set<std::uint32_t> done;
    std::function<bool(std::uint32_t, std::set<std::uint32_t>&)> cycles = [&](std::uint32_t id, std::set<std::uint32_t>& path) {
        if (path.contains(id)) return true;
        if (done.contains(id)) return false;
        const SpellTemplate* spell = find(id);
        if (!spell) return false;
        path.insert(id);
        for (const auto& effect : spell->effects) {
            if ((effect.type == EffectType::trigger_spell || effect.aura == AuraType::proc_trigger_spell) &&
                cycles(effect.trigger_spell_id, path))
                return true;
        }
        path.erase(id);
        done.insert(id);
        return false;
    };
    for (const auto& [id, spell] : spells_) {
        std::set<std::uint32_t> path;
        if (cycles(id, path)) bad(id, "TRIGGER_SPELL cycle");
    }

    std::set<std::uint8_t> classes;
    for (const auto& [id, spell] : spells_) {
        if (spell.class_id != 0) classes.insert(spell.class_id);
    }
    for (const auto& [trainer_id, trainer] : trainers_) {
        if (trainer.class_id == 0) {  // teaches every class with the class lists
            if (!trainer.spells.empty()) problems.push_back("trainer " + std::to_string(trainer_id) + ": a trainer of every class has no spells of its own");
            for (const std::uint8_t class_id : classes) {
                if (!this->trainer(trainer_id, class_id))
                    problems.push_back("trainer " + std::to_string(trainer_id) + ": no list for class " + std::to_string(class_id));
            }
            continue;
        }
        if (trainer.spells.empty()) problems.push_back("trainer " + std::to_string(trainer_id) + ": teaches nothing");
        for (const auto& ts : trainer.spells) {
            const SpellTemplate* spell = find(ts.spell_id);
            if (!spell) problems.push_back("trainer " + std::to_string(trainer_id) + ": unknown spell " + std::to_string(ts.spell_id));
            else if (spell->class_id != trainer.class_id)
                problems.push_back("trainer " + std::to_string(trainer_id) + ": spell " + std::to_string(ts.spell_id) + " of another class");
        }
    }

    std::set<std::tuple<int, int, int>> slots;
    for (const auto& t : talents_) {
        const std::string where = "talent class " + std::to_string(t.class_id) + " row " + std::to_string(t.row) + " column " +
                                  std::to_string(t.column);
        if (t.row >= kTalentRows || t.column >= kTalentColumns) problems.push_back(where + ": out of the 6 x 3 grid");
        if (!slots.insert({t.class_id, t.row, t.column}).second) problems.push_back(where + ": duplicated");
        if (!find(t.spell_id)) problems.push_back(where + ": unknown spell " + std::to_string(t.spell_id));
    }
    return problems;
}

const SpellTemplate* SpellBook::find(std::uint32_t spell_id) const {
    auto it = spells_.find(spell_id);
    return it == spells_.end() ? nullptr : &it->second;
}

const Trainer* SpellBook::trainer(std::uint32_t trainer_id) const {
    auto it = trainers_.find(trainer_id);
    return it == trainers_.end() ? nullptr : &it->second;
}

const Trainer* SpellBook::trainer(std::uint32_t trainer_id, std::uint8_t class_id) const {
    const Trainer* own = trainer(trainer_id);
    if (!own || own->class_id == class_id) return own;
    if (own->class_id != 0) return nullptr;
    for (const auto& [id, list] : trainers_) {
        if (list.class_id == class_id) return &list;
    }
    return nullptr;
}

const TalentOption* SpellBook::talent(std::uint8_t class_id, std::uint8_t row, std::uint8_t column) const {
    for (const auto& t : talents_) {
        if (t.class_id == class_id && t.row == row && t.column == column) return &t;
    }
    return nullptr;
}

std::vector<std::uint32_t> SpellBook::learn_on_create(std::uint8_t class_id, std::uint8_t race_id) const {
    std::vector<std::uint32_t> out;
    for (const auto& [id, spell] : spells_) {
        if (!spell.learn_on_create) continue;
        const bool class_ok = spell.class_id == 0 || spell.class_id == class_id;
        const bool race_ok = spell.race_id == 0 || spell.race_id == race_id;
        if (class_ok && race_ok) out.push_back(id);
    }
    return out;
}

DrCategory dr_category(Mechanic mechanic) {
    switch (mechanic) {
        case Mechanic::stun: return DrCategory::stun;
        case Mechanic::root: return DrCategory::root;
        case Mechanic::fear: return DrCategory::fear;
        case Mechanic::incapacitate:
        case Mechanic::sleep: return DrCategory::incapacitate;
        case Mechanic::silence: return DrCategory::silence;
        default: return DrCategory::none;
    }
}

bool is_control_aura(AuraType type) {
    switch (type) {
        case AuraType::stun:
        case AuraType::root:
        case AuraType::silence:
        case AuraType::fear:
        case AuraType::sleep:
        case AuraType::incapacitate:
        case AuraType::pacify: return true;
        default: return false;
    }
}

}  // namespace tf::spells
