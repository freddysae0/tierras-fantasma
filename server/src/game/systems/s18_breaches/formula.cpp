#include "game/systems/s18_breaches/formula.hpp"

#include "game/systems/s18_breaches/rng.hpp"

#include <algorithm>
#include <map>

namespace tf::breaches {

namespace {

// Sum of the class effects of this kind that apply to a participant.
std::int64_t class_effect(const Formula& f, const ParticipantInput& p, EffectKind kind) {
    std::int64_t total = 0;
    for (const auto& e : f.class_effects) {
        if (e.class_id == p.class_id && e.kind == kind && (e.mode == DruidMode::none || e.mode == p.mode)) {
            total += e.value_milli;
        }
    }
    return total;
}

const ClassEffect* find_class_effect(const Formula& f, const ParticipantInput& p, EffectKind kind) {
    for (const auto& e : f.class_effects) {
        if (e.class_id == p.class_id && e.kind == kind && (e.mode == DruidMode::none || e.mode == p.mode)) return &e;
    }
    return nullptr;
}

std::int64_t race_effect(const Formula& f, const ParticipantInput& p, EffectKind kind) {
    std::int64_t total = 0;
    for (const auto& e : f.race_effects) {
        if (e.race_id == p.race_id && e.kind == kind) total += e.value_milli;
    }
    return total;
}

std::int64_t apply_milli(std::int64_t value, std::int64_t milli) { return value * (1000 + milli) / 1000; }

struct SideTotals {
    std::int64_t players = 0;       // contributions after personal modifiers
    std::int64_t supplies = 0;      // extra from supplies, before the cap
    std::int64_t enemy_defense = 0; // rogue reduction applied to the other side
    std::int64_t casualty_reduction = 0;
    std::int64_t xp_bonus = 0;
};

SideTotals sum_side(const Formula& f, const std::vector<const ParticipantInput*>& side, Side which,
                    std::size_t enemy_defenders) {
    const auto& c = f.constants;
    SideTotals t;
    for (const ParticipantInput* p : side) {
        std::int64_t value = contribution(c, p->power);
        if (which == Side::attack) {
            std::int64_t bonus = class_effect(f, *p, EffectKind::attack_pct) + race_effect(f, *p, EffectKind::attack_pct);
            const std::int64_t per5 = class_effect(f, *p, EffectKind::attack_per_5_defenders);
            bonus += std::min(c.mage_bonus_cap_milli, per5 * static_cast<std::int64_t>(enemy_defenders / 5));
            value = apply_milli(value, bonus);
            t.enemy_defense += class_effect(f, *p, EffectKind::enemy_defense_pct);
        } else {
            value = apply_milli(value, class_effect(f, *p, EffectKind::defense_pct) + race_effect(f, *p, EffectKind::defense_pct));
            value += class_effect(f, *p, EffectKind::flat_defense);
        }
        t.players += value;
        t.supplies += value * p->supply_bonus_milli / 1000;
        t.casualty_reduction += class_effect(f, *p, EffectKind::casualty_reduction);
        t.xp_bonus += class_effect(f, *p, EffectKind::xp_bonus);
    }
    return t;
}

}  // namespace

std::int64_t participant_power(const FormulaConstants& c, std::uint8_t level, std::int64_t average_item_level) {
    return c.power_per_level * level + c.power_per_item_level * std::max<std::int64_t>(0, average_item_level);
}

std::int64_t contribution(const FormulaConstants& c, std::int64_t power) {
    if (power <= 0) return 0;
    // p * 1000 / (1000 + p * k_dr), scaled by another 1000 for precision.
    return power * 1'000'000'000 / (1'000'000 + power * c.k_dr_milli);
}

BattleOutput resolve_battle(const BattleInput& input, const Formula& formula) {
    const auto& c = formula.constants;
    BattleOutput out;

    // Participants grouped by Brecha, in guid order (input order must not matter).
    std::map<std::uint32_t, std::vector<const ParticipantInput*>> by_brecha;
    for (const auto& p : input.participants) by_brecha[p.brecha_id].push_back(&p);
    for (auto& [id, list] : by_brecha) {
        std::sort(list.begin(), list.end(), [](auto* a, auto* b) { return a->guid < b->guid; });
    }

    std::vector<const BrechaInput*> brechas;
    for (const auto& b : input.brechas) brechas.push_back(&b);
    std::sort(brechas.begin(), brechas.end(), [](auto* a, auto* b) { return a->brecha_id < b->brecha_id; });

    for (const BrechaInput* b : brechas) {
        Pcg32 rng(b->seed);
        std::vector<const ParticipantInput*> attackers, defenders;
        for (const ParticipantInput* p : by_brecha[b->brecha_id]) (p->side == Side::attack ? attackers : defenders).push_back(p);

        BrechaOutcome r;
        r.brecha_id = b->brecha_id;
        r.attackers = static_cast<std::uint32_t>(attackers.size());
        r.defenders = static_cast<std::uint32_t>(defenders.size());
        r.old_owner = r.new_owner = b->owner;
        // Always draw both rolls first, so the casualty draws do not depend on whether they are used.
        r.roll_attack = rng.range(static_cast<std::int32_t>(-c.roll_range_milli), static_cast<std::int32_t>(c.roll_range_milli));
        r.roll_defense = rng.range(static_cast<std::int32_t>(-c.roll_range_milli), static_cast<std::int32_t>(c.roll_range_milli));

        const SideTotals atk = sum_side(formula, attackers, Side::attack, defenders.size());
        const SideTotals def = sum_side(formula, defenders, Side::defense, attackers.size());

        // Attack: players + supplies (capped at +20 % of the players).
        r.attack_raw = atk.players + std::min(atk.supplies, atk.players * c.supply_cap_milli / 1000);
        // Defense: rogues first lower the defenders, then supplies, then the Brecha's own fortification.
        const std::int64_t rogue = std::min(c.enemy_defense_cap_milli, atk.enemy_defense);
        const std::int64_t defenders_value = def.players * (1000 - rogue) / 1000;
        std::int64_t defense = defenders_value + std::min(def.supplies, defenders_value * c.supply_cap_milli / 1000) + b->fortification;
        // Active warlock debuff weakens the whole defense.
        defense = defense * (1000 - std::min(c.debuff_cap_milli, b->debuff_milli)) / 1000;
        r.defense_raw = defense;

        r.attack_final = apply_milli(r.attack_raw, r.roll_attack);
        r.defense_final = apply_milli(r.defense_raw, r.roll_defense);
        const bool contested = !attackers.empty();
        r.flipped = contested && r.attack_final > r.defense_final;  // a tie keeps the defender (R20)
        if (r.flipped) r.new_owner = b->owner == Faction::seal ? Faction::veil : Faction::seal;

        // Warlocks weaken the Brecha for the next battles; it does not stack (the strongest wins)
        // and is dropped if the Brecha changes hands.
        if (!r.flipped) {
            for (const ParticipantInput* p : attackers) {
                if (const ClassEffect* e = find_class_effect(formula, *p, EffectKind::multi_cycle_debuff)) {
                    if (e->value_milli > r.debuff_set_milli) {
                        r.debuff_set_milli = e->value_milli;
                        r.debuff_cycles = e->duration_cycles;
                    }
                }
            }
        }
        out.brechas.push_back(r);

        // Casualties and rewards, attackers then defenders, in guid order.
        for (const auto* side_list : {&attackers, &defenders}) {
            const bool attacking = side_list == &attackers;
            const SideTotals& own = attacking ? atk : def;
            const std::int64_t own_final = attacking ? r.attack_final : r.defense_final;
            const std::int64_t enemy_final = attacking ? r.defense_final : r.attack_final;
            const bool won = attacking ? r.flipped : !r.flipped;
            for (const ParticipantInput* p : *side_list) {
                ParticipantOutcome o;
                o.guid = p->guid;
                o.brecha_id = b->brecha_id;
                o.side = p->side;
                o.contested = contested;
                o.won = contested && won;
                o.eligible = p->eligible;
                o.level = p->level;
                const std::uint32_t draw = rng.below(1000);  // drawn for everyone: stable sequence
                if (contested && class_effect(formula, *p, EffectKind::never_falls) == 0) {
                    const std::int64_t total = own_final + enemy_final;
                    std::int64_t chance = total > 0 ? c.casualty_base_milli * 2 * enemy_final / total : c.casualty_base_milli;
                    const std::int64_t reduction = std::min(c.casualty_reduction_cap_milli, own.casualty_reduction) +
                                                   race_effect(formula, *p, EffectKind::casualty_reduction);
                    chance = chance * (1000 - std::min<std::int64_t>(1000, reduction)) / 1000;
                    o.fallen = draw < chance;
                }

                std::int64_t xp = o.won ? c.xp_win_milli : c.xp_loss_milli;
                xp = apply_milli(xp, std::min(c.xp_bonus_cap_milli, own.xp_bonus));
                std::int64_t honor = 0;
                if (contested) {
                    honor = c.honor_participation;
                    if (o.won) honor = honor * c.honor_win_milli / 1000;
                    if (o.won && r.flipped) honor = honor * c.honor_flip_milli / 1000;
                    o.loot_table = o.won ? b->loot_table_win : b->loot_table_loss;
                    o.loot_seed = mix_seed(b->seed, p->guid, 0x100f);
                }
                if (o.fallen) {
                    xp /= 2;
                    honor /= 2;
                }
                o.consume_supplies = contested;
                if (p->eligible) {
                    o.xp_milli = xp;
                    o.honor = static_cast<std::uint32_t>(honor);
                } else {
                    o.loot_table = 0;
                    o.loot_seed = 0;
                }
                out.participants.push_back(o);
            }
        }
    }
    return out;
}

}  // namespace tf::breaches
