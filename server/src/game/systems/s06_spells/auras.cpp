// Auras: application rules, periodic ticks, controls, diminishing returns,
// shields and dispels ("Reglas de aplicación de auras" of the spec, R9-R17).
#include "game/systems/s06_spells/spells.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>
#include <utility>

namespace tf::spells {

namespace {

constexpr std::uint8_t kAuraFlagNegative = 1;
constexpr std::uint8_t kAuraFlagCancellable = 2;
constexpr std::uint8_t kAuraFlagHidden = 4;
constexpr std::uint32_t kFearStepMs = 500;
constexpr float kFearStepTiles = 0.6f;

bool is_player(const Entity& e) { return e.guid().type() == GuidType::player; }

bool has_aura_type(const Aura& aura, AuraType type) {
    return std::any_of(aura.spell->effects.begin(), aura.spell->effects.end(), [&](const SpellEffect& e) { return e.aura == type; });
}

bool is_control(const Aura& aura) {
    return std::any_of(aura.spell->effects.begin(), aura.spell->effects.end(), [](const SpellEffect& e) { return is_control_aura(e.aura); });
}

bool touches_stats(const SpellTemplate& spell) {
    return std::any_of(spell.effects.begin(), spell.effects.end(), [](const SpellEffect& e) {
        return e.aura == AuraType::mod_stat || e.aura == AuraType::mod_stat_pct || e.aura == AuraType::mod_max_health ||
               e.aura == AuraType::mod_resistance || e.aura == AuraType::mod_armor_pct || e.aura == AuraType::mod_attack_power || e.aura == AuraType::mod_spell_power ||
               e.aura == AuraType::mod_crit_pct || e.aura == AuraType::mod_haste_pct || e.aura == AuraType::mod_power_regen_pct;
    });
}

// The flat bonuses with their own aura type, as codes of 03.
bool gives_stat(const SpellEffect& e, std::uint8_t stat) {
    switch (e.aura) {
        case AuraType::mod_stat: return e.misc == stat;
        case AuraType::mod_max_health: return stat == stat_mod::max_health;
        case AuraType::mod_resistance: return stat == stat_mod::resistance_base + e.misc - 1;  // misc: magic school (1-6)
        case AuraType::mod_attack_power: return stat == stat_mod::attack_power || stat == stat_mod::ranged_attack_power;
        case AuraType::mod_spell_power: return stat == stat_mod::spell_power;
        default: return false;
    }
}

constexpr std::int32_t bit(Mechanic m) { return 1 << static_cast<int>(m); }

// The mechanics of a harmful spell, as a mask: its own and those of its auras.
std::int32_t mechanics_of(const SpellTemplate& spell) {
    if (!spell.is_negative()) return 0;
    std::int32_t mask = spell.mechanic == Mechanic::none ? 0 : bit(spell.mechanic);
    for (const auto& e : spell.effects) {
        switch (e.aura) {
            case AuraType::stun: mask |= bit(Mechanic::stun); break;
            case AuraType::root: mask |= bit(Mechanic::root); break;
            case AuraType::silence: mask |= bit(Mechanic::silence); break;
            case AuraType::fear: mask |= bit(Mechanic::fear); break;
            case AuraType::sleep: mask |= bit(Mechanic::sleep); break;
            case AuraType::incapacitate: mask |= bit(Mechanic::incapacitate); break;
            case AuraType::mod_speed_pct:
                if (e.base_points < 0) mask |= bit(Mechanic::slow);
                break;
            default: break;
        }
    }
    return mask;
}

// MECHANIC_IMMUNITY: the mechanics this spell protects from.
std::int32_t immunities_of(const SpellTemplate& spell) {
    std::int32_t mask = 0;
    for (const auto& e : spell.effects) {
        if (e.aura == AuraType::mechanic_immunity) mask |= e.misc;
    }
    return mask;
}

// Strength of an aura inside its exclusive group: the biggest absolute amount.
std::int32_t strength(const std::array<std::int32_t, kMaxEffects>& amounts) {
    std::int32_t best = 0;
    for (auto a : amounts) best = std::max(best, std::abs(a));
    return best;
}

}  // namespace

// ---------------------------------------------------------- queries ---

bool Spells::has_aura(const Entity& target, std::uint32_t spell_id) const {
    const auto* state = target.get<AuraState>();
    return state && std::any_of(state->auras.begin(), state->auras.end(), [&](const Aura& a) { return a.spell->spell_id == spell_id; });
}

// Codes 0-4 are the Stat values; the rest follow 03's stat_mod codes (MOD_STAT
// with a "stat_mod" number in the data).
std::int32_t Spells::aura_stat_modifier(const Entity& unit, std::uint8_t stat) const {
    const auto* state = unit.get<AuraState>();
    if (!state) return 0;
    std::int32_t total = 0;
    for (const auto& aura : state->auras) {
        for (std::size_t i = 0; i < aura.spell->effects.size(); ++i) {
            const auto& e = aura.spell->effects[i];
            if (gives_stat(e, stat)) total += aura.amounts[i] * aura.stacks;
        }
    }
    return total;
}

std::int32_t Spells::aura_stat_pct(const Entity& unit, std::uint8_t stat) const {
    const auto* state = unit.get<AuraState>();
    if (!state) return 0;
    std::int32_t total = 0;
    for (const auto& aura : state->auras) {
        for (std::size_t i = 0; i < aura.spell->effects.size(); ++i) {
            const auto& e = aura.spell->effects[i];
            if (e.aura == AuraType::mod_stat_pct && e.misc == stat) total += aura.amounts[i] * aura.stacks;
        }
    }
    return total;
}

std::uint32_t Spells::control_flags(const Entity& unit) const {
    const auto* state = unit.get<AuraState>();
    if (!state) return 0;
    std::uint32_t flags = 0;
    for (const auto& aura : state->auras) {
        for (const auto& e : aura.spell->effects) {
            switch (e.aura) {
                case AuraType::stun: flags |= control_stunned; break;
                case AuraType::root: flags |= control_rooted; break;
                case AuraType::silence: flags |= control_silenced; break;
                case AuraType::fear: flags |= control_feared; break;
                case AuraType::sleep: flags |= control_asleep; break;
                case AuraType::incapacitate: flags |= control_incapacitated; break;
                case AuraType::pacify:
                case AuraType::school_immunity: flags |= control_pacified; break;  // Escudo de fe: cannot attack
                case AuraType::stealth: flags |= control_stealthed; break;
                case AuraType::invisibility: flags |= control_invisible; break;
                default: break;
            }
        }
    }
    return flags;
}

std::int32_t Spells::aura_modifier(const Entity& unit, AuraModifier kind) const {
    AuraType type = AuraType::none;
    switch (kind) {
        case AuraModifier::speed_pct: type = AuraType::mod_speed_pct; break;
        case AuraModifier::damage_done_pct: type = AuraType::mod_damage_done_pct; break;
        case AuraModifier::damage_taken_pct: type = AuraType::mod_damage_taken_pct; break;
        case AuraModifier::healing_done_pct: type = AuraType::mod_healing_done_pct; break;
        case AuraModifier::armor_pct: type = AuraType::mod_armor_pct; break;
        case AuraModifier::power_regen_pct: type = AuraType::mod_power_regen_pct; break;
        case AuraModifier::power_cost_pct: type = AuraType::mod_power_cost_pct; break;
        case AuraModifier::crit_pct: type = AuraType::mod_crit_pct; break;
        case AuraModifier::haste_pct: type = AuraType::mod_haste_pct; break;
        case AuraModifier::threat_pct: type = AuraType::mod_threat_pct; break;
    }
    const auto* state = unit.get<AuraState>();
    if (!state) return 0;
    std::int32_t total = 0;
    for (const auto& aura : state->auras) {
        for (std::size_t i = 0; i < aura.spell->effects.size(); ++i) {
            if (aura.spell->effects[i].aura == type) total += aura.amounts[i] * aura.stacks;
        }
    }
    return total;
}

// ---------------------------------------------------------- immunity ---

namespace {

constexpr std::uint32_t bit(Mechanic mechanic) { return 1u << static_cast<std::uint32_t>(mechanic); }

// The contract of 08 does not know the types of 06: the bits have to match.
static_assert(bit(Mechanic::stun) == immune_to::stun && bit(Mechanic::root) == immune_to::root && bit(Mechanic::fear) == immune_to::fear &&
              bit(Mechanic::incapacitate) == immune_to::incapacitate && bit(Mechanic::silence) == immune_to::silence &&
              bit(Mechanic::slow) == immune_to::slow && bit(Mechanic::sleep) == immune_to::sleep);

Mechanic mechanic_of(const SpellEffect& effect) {
    if (effect.type != EffectType::apply_aura) return Mechanic::none;
    switch (effect.aura) {
        case AuraType::stun: return Mechanic::stun;
        case AuraType::root: return Mechanic::root;
        case AuraType::fear: return Mechanic::fear;
        case AuraType::incapacitate: return Mechanic::incapacitate;
        case AuraType::silence: return Mechanic::silence;
        case AuraType::sleep: return Mechanic::sleep;
        case AuraType::mod_speed_pct: return effect.base_points < 0 ? Mechanic::slow : Mechanic::none;
        default: return Mechanic::none;
    }
}

bool immune_slow(const SpellEffect& effect, std::uint32_t immune) {
    return mechanic_of(effect) == Mechanic::slow && (immune & bit(Mechanic::slow)) != 0;
}

}  // namespace

std::uint32_t Spells::immune_mechanics(const Entity& unit) const {
    std::uint32_t mask = 0;
    if (unit.guid().type() == GuidType::creature) {  // bosses, and whoever its template says (08, R16)
        if (const auto* creatures = world_.services().get<ICreatures>()) mask |= creatures->immune_mechanics(static_cast<const Creature&>(unit));
    }
    return mask;
}

bool Spells::resists_aura(const Entity& unit, const SpellTemplate& spell, ObjectGuid caster) const {
    if (!spell.is_negative() || caster == unit.guid()) return false;
    const std::uint32_t immune = immune_mechanics(unit);
    if (immune == 0) return false;
    bool anything_left = false, slowed = false;
    for (const auto& effect : spell.effects) {
        if (effect.type != EffectType::apply_aura) continue;
        const Mechanic mechanic = mechanic_of(effect);
        const bool refused = mechanic != Mechanic::none && (immune & bit(mechanic)) != 0;
        if (refused && mechanic != Mechanic::slow) return true;
        if (refused) slowed = true;
        else anything_left = true;
    }
    return slowed && !anything_left;
}

// ------------------------------------------------------- application ---

bool Spells::apply_aura(Entity& target, std::uint32_t spell_id, ObjectGuid caster, std::uint32_t duration_ms) {
    const SpellTemplate* spell = book_.find(spell_id);
    if (!spell || !spell->has_aura_effect()) return false;
    Entity* source = world_.find_entity(caster);
    std::array<std::int32_t, kMaxEffects> amounts{};
    for (std::size_t i = 0; i < spell->effects.size(); ++i) {
        if (spell->effects[i].type == EffectType::apply_aura) amounts[i] = effect_value(source ? *source : target, *spell, spell->effects[i], target);
    }
    return add_aura(target, *spell, caster, caster.type() == GuidType::player, amounts, duration_ms);
}

bool Spells::add_aura(Entity& target, const SpellTemplate& spell, ObjectGuid caster, bool caster_is_player,
                      std::array<std::int32_t, kMaxEffects> amounts, std::uint32_t duration_override) {
    if (spell.is_negative() && is_evading(target)) return false;
    if (resists_aura(target, spell, caster)) {
        metrics().increment("spells.control_immune");
        return false;
    }
    if (spell.is_negative() && caster != target.guid()) {  // a slow with something else: only the rest acts
        const std::uint32_t immune = immune_mechanics(target);
        for (std::size_t i = 0; immune != 0 && i < spell.effects.size(); ++i) {
            if (immune_slow(spell.effects[i], immune)) amounts[i] = 0;
        }
    }
    auto& state = target.get_or_add<AuraState>();
    const auto now = world_.now_ms();
    std::uint32_t duration = duration_override ? duration_override : spell.duration_ms;

    // Immunity (Escudo de fe) to harmful auras of others.
    if (spell.is_negative() && caster != target.guid() &&
        std::any_of(state.auras.begin(), state.auras.end(), [](const Aura& a) { return has_aura_type(a, AuraType::school_immunity); }))
        return false;

    if (const std::int32_t mechanics = mechanics_of(spell); mechanics != 0 &&
        std::any_of(state.auras.begin(), state.auras.end(), [&](const Aura& a) { return (immunities_of(*a.spell) & mechanics) != 0; }))
        return false;
    if (const std::int32_t immune = immunities_of(spell); immune != 0) {  // it also frees from what was there
        remove_auras_if(target, [&](const Aura& a) { return (mechanics_of(*a.spell) & immune) != 0; });
    }

    // Controls: diminishing returns in PvP and the 8 s cap on players (R14).
    const bool control = std::any_of(spell.effects.begin(), spell.effects.end(), [](const SpellEffect& e) { return is_control_aura(e.aura); });
    if (control && is_player(target)) {
        const DrCategory category = dr_category(spell.mechanic);
        if (category != DrCategory::none && caster_is_player) {
            auto& dr = state.diminishing[category];
            if (dr.count > 0 && now - dr.last_applied >= settings_.dr_reset_ms) dr.count = 0;
            if (dr.count >= 3) {
                metrics().increment("dr_immune_total{category=" + std::to_string(static_cast<int>(category)) + "}");
                return false;
            }
            duration >>= dr.count;  // 100 %, 50 %, 25 %
            ++dr.count;
            dr.last_applied = now;
        }
        if (duration == 0 || duration > settings_.pvp_max_control_ms) duration = settings_.pvp_max_control_ms;
    }

    // Same spell from the same caster: refresh (and stack).
    for (auto& aura : state.auras) {
        if (aura.spell != &spell || aura.caster != caster) continue;
        aura.stacks = static_cast<std::uint8_t>(std::min<int>(aura.stacks + 1, spell.max_stacks));
        aura.duration_ms = duration;
        aura.expires_at = duration ? now + duration : 0;
        aura.amounts = amounts;
        for (std::size_t i = 0; i < spell.effects.size(); ++i) {
            if (spell.effects[i].aura == AuraType::absorb) aura.absorb_left = static_cast<std::uint32_t>(std::max(0, amounts[i]));
        }
        aura.charges = spell.proc_charges;
        // The tick in progress is not lost: next_tick stays as it was (R10, case 8).
        if (touches_stats(spell)) {
            if (auto* stats = world_.services().get<IUnitStats>()) stats->recalculate(target);
        }
        send_aura_update(target, aura);
        return true;
    }

    // Same spell from another caster: periodic debuffs coexist; the rest is replaced.
    const bool coexists = spell.is_negative() && spell.is_periodic();
    if (!coexists) remove_auras_if(target, [&](const Aura& a) { return a.spell == &spell; });

    // Exclusive group: only the strongest acts. With items, the last one: they are
    // different things (armor, agility...) and the one just spent cannot be lost.
    if (!spell.exclusive_group.empty()) {
        for (const auto& aura : state.auras) {
            if (!spell.has(attr_item) && aura.spell->exclusive_group == spell.exclusive_group && strength(aura.amounts) > strength(amounts)) return false;
        }
        remove_auras_if(target, [&](const Aura& a) { return a.spell->exclusive_group == spell.exclusive_group; });
    }

    // Limit of 32: the new one replaces the oldest non-control aura of another caster.
    if (state.auras.size() >= kMaxAuras) {
        std::optional<std::size_t> victim;
        for (std::size_t i = 0; i < state.auras.size(); ++i) {
            const auto& a = state.auras[i];
            if (is_control(a) || a.spell->has(attr_persists_through_death) || a.caster == target.guid()) continue;
            if (!victim || a.applied_at < state.auras[*victim].applied_at) victim = i;
        }
        if (!victim) return false;
        log::warn("aura.limit_reached", {{"unit_id", target.guid().raw}, {"spell_id", state.auras[*victim].spell->spell_id}});
        remove_aura_at(target, *victim);
    }

    Aura aura;
    aura.spell = &spell;
    aura.caster = caster;
    aura.duration_ms = duration;
    aura.applied_at = now;
    aura.expires_at = duration ? now + duration : 0;
    aura.amounts = amounts;
    aura.charges = spell.proc_charges;
    for (std::size_t i = 0; i < spell.effects.size(); ++i) {
        if (spell.effects[i].period_ms) aura.next_tick[i] = now + spell.effects[i].period_ms;
        if (spell.effects[i].aura == AuraType::absorb) aura.absorb_left = static_cast<std::uint32_t>(std::max(0, amounts[i]));
    }
    std::array<bool, kMaxAuras> used{};
    for (const auto& a : state.auras) used[a.slot] = true;
    while (used[aura.slot]) ++aura.slot;
    state.auras.push_back(aura);
    active_.insert(target.guid());

    // Hard controls (and silence for spells) stop the cast in progress.
    if (auto* cast = target.get<CastState>(); cast && cast->casting) {
        const bool silenced = std::any_of(spell.effects.begin(), spell.effects.end(), [](const SpellEffect& e) { return e.aura == AuraType::silence; });
        const bool hard = std::any_of(spell.effects.begin(), spell.effects.end(), [](const SpellEffect& e) {
            return e.aura == AuraType::stun || e.aura == AuraType::fear || e.aura == AuraType::sleep || e.aura == AuraType::incapacitate;
        });
        if (hard || (silenced && !cast->casting->spell->has(attr_physical))) fail_cast(target, SpellFailReason::SPELL_FAILED_INTERRUPTED, true);
    }
    if (touches_stats(spell)) {
        if (auto* stats = world_.services().get<IUnitStats>()) stats->recalculate(target);
    }
    send_aura_update(target, state.auras.back());
    world_.events().publish(AuraApplied{target.guid(), caster, spell.spell_id});
    return true;
}

void Spells::remove_aura_at(Entity& target, std::size_t index) {
    auto* state = target.get<AuraState>();
    if (!state || index >= state->auras.size()) return;
    const Aura aura = state->auras[index];
    state->auras.erase(state->auras.begin() + static_cast<std::ptrdiff_t>(index));
    if (touches_stats(*aura.spell)) {
        if (auto* stats = world_.services().get<IUnitStats>()) stats->recalculate(target);
    }
    send_aura_cleared(target, aura.slot);
    world_.events().publish(AuraRemoved{target.guid(), aura.spell->spell_id});
}

void Spells::remove_auras_if(Entity& target, const std::function<bool(const Aura&)>& predicate) {
    auto* state = target.get<AuraState>();
    if (!state) return;
    for (std::size_t i = state->auras.size(); i-- > 0;) {
        if (i < state->auras.size() && predicate(state->auras[i])) remove_aura_at(target, i);
    }
}

void Spells::remove_aura(Entity& target, std::uint32_t spell_id) {
    remove_auras_if(target, [&](const Aura& a) { return a.spell->spell_id == spell_id; });
}

bool Spells::cancel_aura(Player& player, std::uint32_t spell_id) {
    const auto* state = player.get<AuraState>();
    if (!state) return false;
    const bool allowed = std::any_of(state->auras.begin(), state->auras.end(), [&](const Aura& a) {
        return a.spell->spell_id == spell_id && !a.spell->is_negative() && a.spell->has(attr_cancellable);  // R12
    });
    if (allowed) remove_aura(player, spell_id);
    return allowed;
}

// R13: one aura at a time, the most recent first; buffs of enemies or debuffs of allies.
std::size_t Spells::dispel(Entity& caster, Entity& target, std::int32_t dispel_mask, std::int32_t count) {
    auto* state = target.get<AuraState>();
    if (!state) return 0;
    const bool enemy = hostile(caster, target);
    std::size_t removed = 0;
    while (removed < static_cast<std::size_t>(count)) {
        std::optional<std::size_t> pick;
        for (std::size_t i = 0; i < state->auras.size(); ++i) {
            const auto& a = state->auras[i];
            if (a.spell->dispel == DispelType::none || !((dispel_mask >> static_cast<int>(a.spell->dispel)) & 1)) continue;
            if (a.spell->is_negative() == enemy) continue;  // enemy: buffs only; ally: debuffs only
            if (!pick || a.applied_at >= state->auras[*pick].applied_at) pick = i;
        }
        if (!pick) break;
        metrics().increment("dispel_total{dispel_type=" + std::to_string(static_cast<int>(state->auras[*pick].spell->dispel)) + "}");
        remove_aura_at(target, *pick);
        ++removed;
    }
    return removed;
}

// R15 and reflects: what damage does to auras.
void Spells::on_damage(const DamageDealt& event) {
    Entity* victim = world_.find_entity(event.victim);
    Entity* attacker = world_.find_entity(event.attacker);
    if (attacker && attacker != victim) {
        remove_auras_if(*attacker, [](const Aura& a) { return (a.spell->aura_interrupt_flags & aura_interrupt_on_attack) != 0; });
    }
    if (event.amount == 0) return;
    if (attacker && attacker != victim) {
        if (event.spell_id == 0) run_procs(*attacker, ProcEvent::swing, 0, victim);
        run_procs(*attacker, ProcEvent::hit, event.spell_id, victim);
        if (victim) run_procs(*victim, ProcEvent::hit_taken, event.spell_id, attacker);
    }
    if (!victim) return;
    auto* state = victim->get<AuraState>();
    if (!state) return;

    std::uint32_t threshold = 0;
    if (auto* stats = world_.services().get<IUnitStats>()) threshold = stats->max_health(*victim) / 10;
    for (auto& aura : state->auras) {
        if (has_aura_type(aura, AuraType::fear) || has_aura_type(aura, AuraType::root)) aura.damage_taken += event.amount;
    }
    remove_auras_if(*victim, [&](const Aura& a) {
        if (a.spell->aura_interrupt_flags & aura_interrupt_on_damage) return true;
        if (has_aura_type(a, AuraType::sleep) || has_aura_type(a, AuraType::incapacitate)) return true;
        if ((has_aura_type(a, AuraType::fear) || has_aura_type(a, AuraType::root)) && a.damage_taken >= threshold) return true;
        return false;
    });

    // Reflect (Escudo de esquirlas): hurts whoever hits, until its charges run out.
    if (!attacker || attacker == victim) return;
    for (std::size_t i = 0; i < state->auras.size(); ++i) {
        Aura& aura = state->auras[i];
        if (aura.spell->spell_id == event.spell_id) return;  // never reflect a reflect
        for (std::size_t e = 0; e < aura.spell->effects.size(); ++e) {
            if (aura.spell->effects[e].aura != AuraType::damage_reflect_flat) continue;
            const auto spell_id = aura.spell->spell_id;
            const auto amount = static_cast<std::uint32_t>(std::max(0, aura.amounts[e]));
            const DamageSchool school = aura.spell->school;
            const bool last = aura.charges == 1;
            if (aura.charges > 0) --aura.charges;
            if (last) remove_aura_at(*victim, i);
            const bool outer = std::exchange(in_proc_, true);  // the owner did not strike: it sets off nothing
            deal_damage(*victim, *attacker, amount, school, spell_id);
            in_proc_ = outer;
            return;
        }
    }
}

std::uint32_t Spells::absorb_damage(Entity& victim, std::uint32_t amount, DamageSchool /*school*/) {
    auto* state = victim.get<AuraState>();
    if (!state || amount == 0) return amount;
    for (const auto& aura : state->auras) {
        if (has_aura_type(aura, AuraType::school_immunity)) return 0;
    }
    for (std::size_t i = 0; i < state->auras.size() && amount > 0;) {
        Aura& aura = state->auras[i];
        if (!has_aura_type(aura, AuraType::absorb)) {
            ++i;
            continue;
        }
        const std::uint32_t taken = std::min(aura.absorb_left, amount);
        aura.absorb_left -= taken;
        amount -= taken;
        if (aura.absorb_left == 0) remove_aura_at(victim, i);
        else ++i;
    }
    if (const auto* stats = world_.services().get<IUnitStats>(); stats && amount >= stats->health(victim) && cheat_death(victim)) return 0;
    return amount;
}

// CHEAT_DEATH: the deadly hit leaves 1 point of health, spends the aura and
// casts its spell (usually a heal) on the owner.
bool Spells::cheat_death(Entity& victim) {
    auto* state = victim.get<AuraState>();
    auto* stats = world_.services().get<IUnitStats>();
    if (!stats->is_alive(victim)) return false;
    for (std::size_t i = 0; i < state->auras.size(); ++i) {
        for (const auto& effect : state->auras[i].spell->effects) {
            if (effect.aura != AuraType::cheat_death) continue;
            const std::uint32_t trigger = effect.trigger_spell_id, spell_id = state->auras[i].spell->spell_id;
            remove_aura_at(victim, i);
            stats->modify_health(victim, 1 - static_cast<std::int32_t>(stats->health(victim)));
            if (const SpellTemplate* spell = book_.find(trigger)) execute(victim, *spell, &victim, victim.position, 0, true);
            metrics().increment("spell_cheat_death_total{spell_id=" + std::to_string(spell_id) + "}");
            return true;
        }
    }
    return false;
}

void Spells::run_procs(Entity& owner, ProcEvent event, std::uint32_t spell_id, Entity* other) {
    if (in_proc_ && event != ProcEvent::kill) return;
    if (ticking_ && event == ProcEvent::hit_taken) return;
    const auto* state = owner.get<AuraState>();
    if (!state || !alive(owner)) return;
    const auto now = world_.now_ms();

    // The list of auras changes while they act: note first the ones that answer.
    struct Due {
        const SpellTemplate* spell;
        ObjectGuid caster;
        std::size_t effect;
    };
    std::vector<Due> due;
    for (const auto& aura : state->auras) {
        for (std::size_t i = 0; i < aura.spell->effects.size(); ++i) {
            const auto& e = aura.spell->effects[i];
            if (e.aura != AuraType::proc_trigger_spell || e.proc_on != event || aura.proc_ready[i] > now) continue;
            if (e.proc_spell_id ? e.proc_spell_id != spell_id : ticking_) continue;
            due.push_back({aura.spell, aura.caster, i});
        }
    }
    const ObjectGuid other_guid = other ? other->guid() : ObjectGuid{};
    for (const auto& d : due) {
        const auto& effect = d.spell->effects[d.effect];
        const SpellTemplate* triggered = book_.find(effect.trigger_spell_id);
        Entity* target = &owner;
        if (triggered && triggered->target_type != TargetType::self && triggered->target_type != TargetType::ally) {
            target = other_guid.empty() ? nullptr : world_.find_entity(other_guid);
            if (!target || !alive(*target)) continue;
        }
        if (effect.proc_chance_pct < 100 && random_upto(99) >= effect.proc_chance_pct) continue;
        auto& auras = owner.get<AuraState>()->auras;
        const auto it = std::find_if(auras.begin(), auras.end(), [&](const Aura& a) { return a.spell == d.spell && a.caster == d.caster; });
        if (it == auras.end()) continue;
        it->proc_ready[d.effect] = now + effect.proc_cooldown_ms;
        if (it->charges > 0 && --it->charges == 0) remove_aura_at(owner, static_cast<std::size_t>(it - auras.begin()));
        metrics().increment("spell_proc_total{spell_id=" + std::to_string(d.spell->spell_id) + "}");
        if (!triggered) continue;
        const bool outer = std::exchange(in_proc_, true);
        execute(owner, *triggered, target, target->position, 0, true);
        in_proc_ = outer;
        if (!alive(owner)) return;
    }
}

// R11: death removes every aura except PERSISTS_THROUGH_DEATH, and the cast.
void Spells::on_death(Entity& unit) {
    if (is_casting(unit)) fail_cast(unit, SpellFailReason::SPELL_FAILED_CASTER_DEAD, true);
    remove_auras_if(unit, [](const Aura& a) { return !a.spell->has(attr_persists_through_death); });
}

// ------------------------------------------------------------- ticks ---

void Spells::update_auras() {
    const auto now = world_.now_ms();
    for (ObjectGuid guid : std::vector<ObjectGuid>(active_.begin(), active_.end())) {
        Entity* unit = world_.find_entity(guid);
        if (!unit) {
            active_.erase(guid);
            continue;
        }
        // Periodic effects: collect every tick due up to now (and up to the
        // expiry, inclusive) first, then run them: a tick can remove auras
        // (damage breaks fear), so the list may change while ticking.
        struct DueTick {
            const SpellTemplate* spell;
            ObjectGuid caster;
            std::size_t effect;
        };
        std::vector<DueTick> due;
        if (auto* state = unit->get<AuraState>()) {
            for (auto& aura : state->auras) {
                for (std::size_t e = 0; e < aura.spell->effects.size(); ++e) {
                    const auto period = aura.spell->effects[e].period_ms;
                    while (period && aura.next_tick[e] <= now && (aura.expires_at == 0 || aura.next_tick[e] <= aura.expires_at)) {
                        aura.next_tick[e] += period;
                        due.push_back({aura.spell, aura.caster, e});
                    }
                }
            }
        }
        for (const auto& tick : due) {
            auto* state = unit->get<AuraState>();
            auto it = std::find_if(state->auras.begin(), state->auras.end(),
                                   [&](const Aura& a) { return a.spell == tick.spell && a.caster == tick.caster; });
            if (it != state->auras.end()) tick_aura(*unit, *it, tick.effect);
        }
        if (auto* state = unit->get<AuraState>()) {
            remove_auras_if(*unit, [&](const Aura& a) { return a.expires_at != 0 && a.expires_at <= now; });
            if (const auto* stats = world_.services().get<IUnitStats>(); stats && !stats->is_sitting(*unit))
                remove_auras_if(*unit, [](const Aura& a) { return a.spell->has(attr_sitting); });
            if (control_flags(*unit) & control_feared) step_feared(*unit, *state);
        }
        const bool casting = is_casting(*unit);
        const auto* state = unit->get<AuraState>();
        if (!casting && (!state || state->auras.empty())) active_.erase(guid);
    }
}

void Spells::tick_aura(Entity& target, Aura& aura, std::size_t effect_index) {
    const auto& effect = aura.spell->effects[effect_index];
    const std::uint32_t amount = static_cast<std::uint32_t>(std::max(0, aura.amounts[effect_index])) * aura.stacks;
    Entity* caster = world_.find_entity(aura.caster);
    const auto spell_id = aura.spell->spell_id;
    const DamageSchool school = aura.spell->school;
    const ObjectGuid caster_guid = aura.caster;  // `aura` may be gone after dealing damage
    const bool outer = std::exchange(ticking_, true);
    switch (effect.aura) {
        case AuraType::periodic_damage:
            if (caster) deal_damage(*caster, target, amount, school, spell_id);
            break;
        case AuraType::periodic_heal: {
            Entity& healer = caster ? *caster : target;
            const double healing = amount * (100 + aura_modifier(healer, AuraModifier::healing_done_pct)) / 100.0;
            heal(healer, target, static_cast<std::uint32_t>(std::max(0L, std::lround(healing))), spell_id);
            break;
        }
        case AuraType::periodic_energize:
            if (auto* stats = world_.services().get<IUnitStats>();
                stats && (effect.misc == 0 || static_cast<std::int32_t>(stats->power_type(target)) == effect.misc))
                stats->modify_power(target, static_cast<std::int32_t>(amount));
            break;
        case AuraType::periodic_leech:
            if (caster) {
                const auto dealt = deal_damage(*caster, target, amount, school, spell_id);
                if (Entity* again = world_.find_entity(caster_guid)) heal(*again, *again, dealt, spell_id);
            }
            break;
        default: break;
    }
    ticking_ = outer;
}

// R17: the server moves a feared unit (random direction, never into blocked terrain).
void Spells::step_feared(Entity& unit, AuraState& state) {
    const auto now = world_.now_ms();
    if (state.next_fear_step > now) return;
    state.next_fear_step = now + kFearStepMs;
    const float angle = std::uniform_real_distribution<float>(0.0f, 2.0f * std::numbers::pi_v<float>)(rng_);
    Position to = unit.position;
    to.x += std::cos(angle) * kFearStepTiles;
    to.y += std::sin(angle) * kFearStepTiles;
    if (auto* terrain = world_.services().get<ITerrain>(); terrain && !terrain->is_walkable(to.map_id, to.x, to.y)) return;
    if (auto* vis = world_.services().get<IVisibility>()) vis->relocate(unit, to);
    else unit.position = to;
}

// ---------------------------------------------------------- packets ---

Packet Spells::aura_packet(const Entity& unit, const Aura& aura) const {
    std::uint8_t flags = 0;
    if (aura.spell->is_negative()) flags |= kAuraFlagNegative;
    if (aura.spell->has(attr_cancellable)) flags |= kAuraFlagCancellable;
    if (aura.spell->has(attr_hidden)) flags |= kAuraFlagHidden;
    const auto now = world_.now_ms();
    ByteBuffer b;
    b.write_u64(unit.guid().raw);
    b.write_u8(aura.slot);
    b.write_u32(aura.spell->spell_id);
    b.write_u64(aura.caster.raw);
    b.write_u8(aura.stacks);
    b.write_u32(aura.duration_ms);
    b.write_u32(aura.expires_at > now ? static_cast<std::uint32_t>(aura.expires_at - now) : 0u);
    b.write_u8(flags);
    return {Opcode::SMSG_AURA_UPDATE, std::move(b)};
}

void Spells::send_aura_update(const Entity& unit, const Aura& aura) {
    Packet packet = aura_packet(unit, aura);
    if (aura.spell->has(attr_hidden)) send_to_player(unit, std::move(packet));  // R20: hidden auras only to their owner
    else send_to_viewers(unit, packet, true);
}

void Spells::send_aura_cleared(const Entity& unit, std::uint8_t slot) {
    ByteBuffer b;
    b.write_u64(unit.guid().raw);
    b.write_u8(slot);
    b.write_u32(0);
    b.write_u64(0);
    b.write_u8(0);
    b.write_u32(0);
    b.write_u32(0);
    b.write_u8(0);
    send_to_viewers(unit, {Opcode::SMSG_AURA_UPDATE, std::move(b)}, true);
}

void Spells::send_auras_to(Player& viewer, const Entity& unit) {
    const auto* state = unit.get<AuraState>();
    if (!state) return;
    for (const auto& aura : state->auras) {
        if (aura.spell->has(attr_hidden) && viewer.guid() != unit.guid()) continue;
        world_.send_to(viewer, aura_packet(unit, aura));
    }
}

}  // namespace tf::spells
