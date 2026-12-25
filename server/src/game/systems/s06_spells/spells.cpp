// Casting: validation, cast time, GCD, cooldowns, costs and effects
// (docs/sistemas/06-habilidades-talentos-y-auras.md and the list "Validación
// de un lanzamiento" of 05-combate.md).
#include "game/systems/s06_spells/spells.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s07_death.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s15_social.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <cmath>

namespace tf::spells {

namespace {

// Escudo de fe: no harmful spell of others gets through.
bool immune_to_harm(const Entity& unit) {
    const auto* auras = unit.get<AuraState>();
    return auras && std::any_of(auras->auras.begin(), auras->auras.end(), [](const Aura& a) {
               return std::any_of(a.spell->effects.begin(), a.spell->effects.end(),
                                  [](const SpellEffect& e) { return e.aura == AuraType::school_immunity; });
           });
}

constexpr double kPhysicalCrit = 2.0, kSpellCrit = 1.5;  // 05, R7
constexpr std::uint8_t kHunter = 3;  // its abilities use the ranged attack power

bool is_player(const Entity& e) { return e.guid().type() == GuidType::player; }

Faction faction_of(const Entity& e) {
    if (const auto* p = dynamic_cast<const Player*>(&e)) return p->faction;
    if (const auto* c = dynamic_cast<const Creature*>(&e)) return c->faction;
    return Faction::none;
}

float centre_distance(const Position& a, const Position& b) { return std::hypot(a.x - b.x, a.y - b.y); }

// Unit vector of a facing (y grows southwards, like the tile map).
void facing_vector(Facing facing, float& dx, float& dy) {
    switch (facing) {
        case Facing::south: dx = 0; dy = 1; break;
        case Facing::west: dx = -1; dy = 0; break;
        case Facing::north: dx = 0; dy = -1; break;
        case Facing::east: dx = 1; dy = 0; break;
    }
}

}  // namespace

const char* learn_source_name(LearnSource source) {
    switch (source) {
        case LearnSource::create: return "CREATE";
        case LearnSource::trainer: return "TRAINER";
        case LearnSource::quest: return "QUEST";
        case LearnSource::item: return "ITEM";
        case LearnSource::gm: return "GM";
    }
    return "GM";
}

std::optional<LearnSource> parse_learn_source(std::string_view name) {
    for (auto s : {LearnSource::create, LearnSource::trainer, LearnSource::quest, LearnSource::item, LearnSource::gm}) {
        if (name == learn_source_name(s)) return s;
    }
    return std::nullopt;
}

Spells::Spells(World& world, SpellBook book, SpellsSettings settings)
    : world_(world), book_(std::move(book)), settings_(settings),
      rng_(settings.random_seed ? settings.random_seed : std::random_device{}()) {}

// ------------------------------------------------------------ helpers ---

bool Spells::hostile(const Entity& a, const Entity& b) const {
    if (a.guid() == b.guid()) return false;
    if (auto* combat = world_.services().get<ICombat>()) return combat->can_attack(a, b);
    const Faction fa = faction_of(a), fb = faction_of(b);
    if (is_player(a) && is_player(b)) return fa != fb;
    if (!is_player(a) && !is_player(b)) return false;  // creatures do not fight each other
    // player vs creature: monsters (faction none) and the other faction's NPCs
    return fa == Faction::none || fb == Faction::none || fa != fb;
}

bool Spells::is_evading(const Entity& unit) const {
    if (unit.guid().type() != GuidType::creature) return false;
    const auto* creatures = world_.services().get<ICreatures>();
    return creatures && creatures->is_evading(static_cast<const Creature&>(unit));
}

bool Spells::alive(const Entity& unit) const {
    auto* stats = world_.services().get<IUnitStats>();
    return stats ? stats->is_alive(unit) : true;
}

float Spells::distance(const Entity& a, const Entity& b) const {
    if (auto* vis = world_.services().get<IVisibility>()) return vis->distance(a, b);
    const float d = centre_distance(a.position, b.position) - a.radius - b.radius;
    return d > 0.0f ? d : 0.0f;
}

std::uint8_t Spells::level_of(const Entity& unit) const {
    if (const auto* p = dynamic_cast<const Player*>(&unit)) return p->level;
    if (const auto* c = dynamic_cast<const Creature*>(&unit)) return c->level;
    return 1;
}

std::uint32_t Spells::random_upto(std::int32_t sides) {
    if (sides <= 0) return 0;
    return std::uniform_int_distribution<std::uint32_t>(0, static_cast<std::uint32_t>(sides))(rng_);
}

std::uint32_t Spells::deal_damage(Entity& attacker, Entity& victim, std::uint32_t amount, DamageSchool school, std::uint32_t spell_id,
                                  bool critical) {
    if (amount == 0) return 0;
    if (auto* combat = world_.services().get<ICombat>()) return combat->deal_damage(attacker, victim, amount, school, spell_id, critical);
    // Without 05 (tests, tools): shields here, then health directly.
    amount = absorb_damage(victim, amount, school);
    std::uint32_t applied = amount;
    if (auto* stats = world_.services().get<IUnitStats>()) applied = static_cast<std::uint32_t>(-stats->modify_health(victim, -static_cast<std::int32_t>(amount)));
    world_.events().publish(DamageDealt{attacker.guid(), victim.guid(), applied, school, spell_id, critical});
    return applied;
}

// Creatures and items never do; ticks do not come through here.
double Spells::crit_multiplier(const Entity& caster, const SpellTemplate& spell, bool physical) {
    const auto* player = dynamic_cast<const Player*>(&caster);
    const auto* stats = world_.services().get<IUnitStats>();
    if (!player || !stats || spell.has(attr_item)) return 1.0;
    const auto d = stats->derived(caster);
    const float chance = !physical ? d.crit_spell : player->class_id == kHunter ? d.crit_ranged : d.crit_melee;
    if (chance <= 0.0f || std::uniform_real_distribution<float>(0.0f, 100.0f)(rng_) >= chance) return 1.0;
    metrics().increment("spell_crit_total");
    return physical ? kPhysicalCrit : kSpellCrit;
}

std::uint32_t Spells::heal(Entity& healer, Entity& target, std::uint32_t amount, std::uint32_t spell_id) {
    if (amount == 0) return 0;
    if (auto* combat = world_.services().get<ICombat>()) return combat->heal(healer, target, amount, spell_id);
    std::uint32_t applied = amount;
    if (auto* stats = world_.services().get<IUnitStats>()) applied = static_cast<std::uint32_t>(stats->modify_health(target, static_cast<std::int32_t>(amount)));
    world_.events().publish(HealingDone{healer.guid(), target.guid(), applied, spell_id});
    return applied;
}

void Spells::send_to_viewers(const Entity& source, const Packet& packet, bool include_self) {
    if (auto* vis = world_.services().get<IVisibility>()) {
        vis->send_to_nearby(source, packet, include_self);
    } else if (include_self) {
        if (const auto* p = dynamic_cast<const Player*>(&source)) world_.send_to(*p, packet);
    }
}

void Spells::send_to_player(const Entity& unit, Packet packet) {
    if (const auto* p = dynamic_cast<const Player*>(&unit)) world_.send_to(*p, std::move(packet));
}

bool Spells::knows_or_talent(const Player& player, std::uint32_t spell_id) const {
    const auto* knowledge = player.get<SpellKnowledge>();
    if (!knowledge) return false;
    if (knowledge->known.contains(spell_id)) return true;
    for (std::size_t row = 0; row < kTalentRows; ++row) {
        const int column = knowledge->talents[row];
        if (column < 0) continue;
        const auto* t = book_.talent(player.class_id, static_cast<std::uint8_t>(row), static_cast<std::uint8_t>(column));
        if (t && t->spell_id == spell_id) return true;
    }
    return false;
}

std::uint32_t Spells::power_cost(const Entity& caster, const SpellTemplate& spell) const {
    std::int64_t cost = spell.power_cost;
    if (spell.power_cost_pct > 0) {
        if (auto* stats = world_.services().get<IUnitStats>()) cost += stats->base_power(caster) * spell.power_cost_pct / 100;
    }
    const std::int32_t pct = aura_modifier(caster, AuraModifier::power_cost_pct);
    cost = cost * (100 + pct) / 100;
    return cost > 0 ? static_cast<std::uint32_t>(cost) : 0u;
}

// ------------------------------------------------------- validation ---

std::optional<SpellFailReason> Spells::check_cast(Entity& caster, const SpellTemplate& spell, Entity*& target, const Position& point, bool finishing) {
    auto* stats = world_.services().get<IUnitStats>();
    auto& cast = caster.get_or_add<CastState>();
    const auto now = world_.now_ms();

    if (!alive(caster)) return SpellFailReason::SPELL_FAILED_CASTER_DEAD;
    if (!finishing && cast.casting) return SpellFailReason::SPELL_FAILED_ALREADY_CASTING;

    const std::uint32_t control = control_flags(caster);
    const std::uint32_t hard_control = control_stunned | control_feared | control_asleep | control_incapacitated;
    if ((control & hard_control) && !spell.has(attr_usable_while_controlled)) return SpellFailReason::SPELL_FAILED_CONTROLLED;
    if ((control & control_silenced) && !spell.has(attr_physical) && !spell.has(attr_usable_while_controlled))
        return SpellFailReason::SPELL_FAILED_SILENCED;
    if (!spell.has(attr_physical) && cast.school_locked_until[static_cast<std::size_t>(spell.school)] > now)
        return SpellFailReason::SPELL_FAILED_SCHOOL_LOCKED;
    if (spell.has(attr_not_in_combat)) {
        auto* combat = world_.services().get<ICombat>();
        if (combat && combat->in_combat(caster)) return SpellFailReason::SPELL_FAILED_IN_COMBAT;
    }

    if (!finishing) {
        if (spell.gcd_ms > 0 && cast.gcd_until > now) return SpellFailReason::SPELL_FAILED_GCD_ACTIVE;
        if (auto it = cast.cooldowns.find(spell.spell_id); it != cast.cooldowns.end() && it->second > now)
            return SpellFailReason::SPELL_FAILED_ON_COOLDOWN;
        if (spell.category_id) {
            if (auto it = cast.category_cooldowns.find(spell.category_id); it != cast.category_cooldowns.end() && it->second > now)
                return SpellFailReason::SPELL_FAILED_ON_COOLDOWN;
        }
    }

    if (spell.requires_stealth && !(control & control_stealthed)) return SpellFailReason::SPELL_FAILED_REQUIREMENTS;
    const bool finisher = std::any_of(spell.effects.begin(), spell.effects.end(),
                                      [](const SpellEffect& e) { return e.type == EffectType::spend_secondary; });
    if (cast.secondary < spell.secondary_cost || (finisher && cast.secondary == 0)) return SpellFailReason::SPELL_FAILED_NO_SECONDARY;

    if (stats) {
        const std::uint32_t cost = power_cost(caster, spell);
        if (cost > 0 && (stats->power_type(caster) != spell.power_type || stats->power(caster) < cost))
            return SpellFailReason::SPELL_FAILED_NO_POWER;
    }

    // Target by type.
    switch (spell.target_type) {
        case TargetType::self: target = &caster; break;
        case TargetType::point: target = nullptr; break;
        case TargetType::ally:
            if (!target) target = &caster;
            if (hostile(caster, *target)) return SpellFailReason::SPELL_FAILED_BAD_TARGET;
            if (!alive(*target)) return SpellFailReason::SPELL_FAILED_TARGET_DEAD;
            break;
        case TargetType::dead_ally:
            if (!target || hostile(caster, *target)) return SpellFailReason::SPELL_FAILED_BAD_TARGET;
            if (alive(*target)) return SpellFailReason::SPELL_FAILED_BAD_TARGET;
            break;
        case TargetType::enemy:
            if (!target || !hostile(caster, *target)) return SpellFailReason::SPELL_FAILED_BAD_TARGET;
            if (!alive(*target)) return SpellFailReason::SPELL_FAILED_TARGET_DEAD;
            break;
        case TargetType::any_unit:
            if (!target) target = &caster;
            if (!alive(*target)) return SpellFailReason::SPELL_FAILED_TARGET_DEAD;
            break;
    }

    if (spell.target_type == TargetType::point) {
        const float d = centre_distance(caster.position, point) - caster.radius;
        if (point.map_id != caster.position.map_id || d > spell.range + (finishing ? settings_.finish_range_margin : 0.0f))
            return SpellFailReason::SPELL_FAILED_OUT_OF_RANGE;
    } else if (target && target != &caster) {
        Position there = target->position;
        float d = 0;
        std::optional<Position> corpse;
        if (spell.target_type == TargetType::dead_ally) {  // 07, R11: the body, wherever the spirit is
            const auto* death = world_.services().get<IDeath>();
            if (const auto* fallen = dynamic_cast<const Player*>(target); death && fallen) corpse = death->corpse_position(*fallen);
        }
        if (corpse) {
            there = *corpse;
            d = std::max(0.0f, centre_distance(caster.position, there) - caster.radius - target->radius);
        } else {
            d = distance(caster, *target);
        }
        if (there.map_id != caster.position.map_id) return SpellFailReason::SPELL_FAILED_OUT_OF_RANGE;
        if (d > spell.range + (finishing ? settings_.finish_range_margin : 0.0f) || d < spell.min_range)
            return SpellFailReason::SPELL_FAILED_OUT_OF_RANGE;
        if (spell.requires_behind) {
            float fx = 0, fy = 0;
            facing_vector(target->position.facing, fx, fy);
            const float to_caster_x = caster.position.x - target->position.x;
            const float to_caster_y = caster.position.y - target->position.y;
            if (fx * to_caster_x + fy * to_caster_y >= 0.0f) return SpellFailReason::SPELL_FAILED_REQUIREMENTS;
        }
    }

    if (target) {
        if (spell.excluded_target_aura && has_aura(*target, spell.excluded_target_aura)) return SpellFailReason::SPELL_FAILED_REQUIREMENTS;
        if (spell.requires_target_health_below_pct && stats) {
            const auto max = stats->max_health(*target);
            if (max > 0 && stats->health(*target) * 100 >= max * spell.requires_target_health_below_pct)
                return SpellFailReason::SPELL_FAILED_REQUIREMENTS;
        }
        if (spell.is_negative() && is_evading(*target)) return SpellFailReason::SPELL_FAILED_IMMUNE;
        if (spell.is_negative() && target != &caster && immune_to_harm(*target)) return SpellFailReason::SPELL_FAILED_IMMUNE;
        // Nothing but a control that will not take: not even started, so it costs nothing.
        const bool only_aura = std::all_of(spell.effects.begin(), spell.effects.end(), [](const SpellEffect& e) {
            return e.type == EffectType::apply_aura && e.target == EffectTarget::target;
        });
        if (only_aura && resists_aura(*target, spell, caster.guid())) return SpellFailReason::SPELL_FAILED_IMMUNE;
    }
    return std::nullopt;  // castable
}

// ----------------------------------------------------------- casting ---

std::optional<SpellFailReason> Spells::player_cast(Player& player, std::uint32_t cast_id, std::uint32_t spell_id, ObjectGuid target, Position point) {
    auto& knowledge = player.get_or_add<SpellKnowledge>();
    const auto now = world_.now_ms();
    while (!knowledge.recent_casts.empty() && now - knowledge.recent_casts.front() >= 1000) knowledge.recent_casts.pop_front();
    if (knowledge.recent_casts.size() >= settings_.casts_per_second) {
        metrics().increment("spell_cast_rate_limited");
        return SpellFailReason::SPELL_FAILED_RATE_LIMITED;
    }
    knowledge.recent_casts.push_back(now);

    const SpellTemplate* spell = book_.find(spell_id);
    if (!spell || !knows_or_talent(player, spell_id)) {
        // R4: another class's or a creature's spell = modified client.
        log::warn("spell.not_known_attempt", {{"character_id", player.guid().counter()}, {"spell_id", spell_id}});
        metrics().increment("spell_not_known_attempt");
        return SpellFailReason::SPELL_FAILED_NOT_KNOWN;
    }
    if (spell->has(attr_passive)) return SpellFailReason::SPELL_FAILED_PASSIVE;
    point.map_id = player.position.map_id;
    return start_cast(player, *spell, target, point, cast_id);
}

bool Spells::cast(Entity& caster, std::uint32_t spell_id, ObjectGuid target) { return !try_cast(caster, spell_id, target); }

std::optional<SpellFailReason> Spells::try_cast(Entity& caster, std::uint32_t spell_id, ObjectGuid target) {
    const SpellTemplate* spell = book_.find(spell_id);
    if (!spell) return SpellFailReason::SPELL_FAILED_NOT_KNOWN;
    Position point = caster.position;
    if (Entity* t = world_.find_entity(target)) point = t->position;
    return start_cast(caster, *spell, target, point, 0);
}

std::optional<SpellFailReason> Spells::start_cast(Entity& caster, const SpellTemplate& spell, ObjectGuid target_guid, Position point, std::uint32_t cast_id) {
    Entity* target = target_guid.empty() ? nullptr : world_.find_entity(target_guid);
    if (!target_guid.empty() && !target && spell.target_type != TargetType::self && spell.target_type != TargetType::point)
        return SpellFailReason::SPELL_FAILED_BAD_TARGET;
    const auto reason = check_cast(caster, spell, target, point, false);
    if (reason) return reason;

    if (spell.cast_time_ms == 0) {
        execute(caster, spell, target, point, cast_id, false);
        return std::nullopt;
    }

    std::uint32_t cast_time_ms = spell.cast_time_ms;
    if (auto* stats = world_.services().get<IUnitStats>()) {
        const double haste = std::max(-75.0, static_cast<double>(stats->derived(caster).haste));
        cast_time_ms = static_cast<std::uint32_t>(std::lround(cast_time_ms * 100.0 / (100.0 + haste)));
    }
    auto& cast = caster.get_or_add<CastState>();
    cast.casting = PendingCast{&spell, cast_id, target ? target->guid() : ObjectGuid{}, point, world_.now_ms() + cast_time_ms};
    if (spell.gcd_ms > 0) {
        cast.gcd_until = world_.now_ms() + spell.gcd_ms;  // the GCD starts with the cast, like WoW
    }
    active_.insert(caster.guid());

    ByteBuffer b;
    b.write_u64(caster.guid().raw);
    b.write_u32(cast_id);
    b.write_u32(spell.spell_id);
    b.write_u64(target ? target->guid().raw : 0);
    b.write_u32(cast_time_ms);
    send_to_viewers(caster, {Opcode::SMSG_SPELL_START, std::move(b)}, true);
    return std::nullopt;
}

void Spells::finish_casts() {
    const auto now = world_.now_ms();
    for (ObjectGuid guid : std::vector<ObjectGuid>(active_.begin(), active_.end())) {
        Entity* caster = world_.find_entity(guid);
        if (!caster) continue;
        auto* cast = caster->get<CastState>();
        if (!cast || !cast->casting || cast->casting->ends_at > now) continue;
        PendingCast pending = *cast->casting;
        Entity* target = pending.target.empty() ? nullptr : world_.find_entity(pending.target);
        if (!pending.target.empty() && !target) {
            fail_cast(*caster, SpellFailReason::SPELL_FAILED_BAD_TARGET, true);
            continue;
        }
        const auto reason = check_cast(*caster, *pending.spell, target, pending.point, true);
        cast->casting.reset();
        if (reason) {
            cast->casting = pending;  // fail_cast clears it and tells the viewers
            fail_cast(*caster, *reason, true);
            continue;
        }
        execute(*caster, *pending.spell, target, pending.point, pending.cast_id, false);
    }
}

void Spells::fail_cast(Entity& caster, SpellFailReason reason, bool broadcast) {
    auto* cast = caster.get<CastState>();
    std::uint32_t spell_id = 0, cast_id = 0;
    if (cast && cast->casting) {
        spell_id = cast->casting->spell->spell_id;
        cast_id = cast->casting->cast_id;
        cast->casting.reset();
        cast->gcd_until = 0;  // an interrupted cast gives the GCD back
    }
    ByteBuffer b;
    b.write_u64(caster.guid().raw);
    b.write_u32(cast_id);
    b.write_u32(spell_id);
    b.write_u8(static_cast<std::uint8_t>(reason));
    Packet packet{Opcode::SMSG_SPELL_FAILED, std::move(b)};
    if (broadcast) send_to_viewers(caster, packet, true);
    else send_to_player(caster, std::move(packet));
}

void Spells::cancel_cast(Entity& caster, std::uint32_t spell_id) {
    auto* cast = caster.get<CastState>();
    if (!cast || !cast->casting || cast->casting->spell->spell_id != spell_id) return;
    fail_cast(caster, SpellFailReason::SPELL_FAILED_CANCELLED, true);
}

bool Spells::is_casting(const Entity& unit) const {
    const auto* cast = unit.get<CastState>();
    return cast && cast->casting.has_value();
}

void Spells::interrupt_cast(Entity& unit) {
    if (is_casting(unit)) fail_cast(unit, SpellFailReason::SPELL_FAILED_INTERRUPTED, true);
}

void Spells::pay_and_start_cooldowns(Entity& caster, const SpellTemplate& spell, bool gcd_already_started) {
    auto& cast = caster.get_or_add<CastState>();
    const auto now = world_.now_ms();
    if (auto* stats = world_.services().get<IUnitStats>()) {
        if (const std::uint32_t cost = power_cost(caster, spell)) stats->modify_power(caster, -static_cast<std::int32_t>(cost));
        if (spell.health_cost_pct) {
            const auto hp = stats->health(caster);
            auto cost = static_cast<std::int32_t>(stats->max_health(caster) * spell.health_cost_pct / 100);
            if (cost >= static_cast<std::int32_t>(hp)) cost = static_cast<std::int32_t>(hp) - 1;  // never kills
            if (cost > 0) stats->modify_health(caster, -cost);
        }
    }
    cast.secondary = static_cast<std::uint8_t>(cast.secondary - std::min(cast.secondary, spell.secondary_cost));
    if (spell.cooldown_ms) cast.cooldowns[spell.spell_id] = now + spell.cooldown_ms;
    if (spell.category_id && spell.category_cooldown_ms) cast.category_cooldowns[spell.category_id] = now + spell.category_cooldown_ms;
    if (spell.gcd_ms && !gcd_already_started) cast.gcd_until = now + spell.gcd_ms;
    if (spell.cooldown_ms || spell.category_cooldown_ms || spell.gcd_ms) {
        ByteBuffer b;
        b.write_u32(spell.spell_id);
        b.write_u32(spell.cooldown_ms);
        b.write_u32(spell.category_id);
        b.write_u32(spell.gcd_ms);
        send_to_player(caster, {Opcode::SMSG_COOLDOWN, std::move(b)});
    }
}

void Spells::execute(Entity& caster, const SpellTemplate& spell, Entity* target, const Position& point, std::uint32_t cast_id, bool triggered) {
    if (!triggered) {
        pay_and_start_cooldowns(caster, spell, spell.cast_time_ms > 0);
        metrics().increment("spell_cast_total{class=" + std::to_string(spell.class_id) + ",spell_id=" + std::to_string(spell.spell_id) + "}");
        world_.events().publish(SpellCast{caster.guid(), target ? target->guid() : ObjectGuid{}, spell.spell_id});
    }

    const ObjectGuid target_guid = target ? target->guid() : ObjectGuid{};  // it may die and be gone before the end

    // Finishers spend every point of Ventaja/Temple and multiply by them.
    std::uint8_t points_spent = 0;
    auto& cast = caster.get_or_add<CastState>();
    if (std::any_of(spell.effects.begin(), spell.effects.end(), [](const SpellEffect& e) { return e.type == EffectType::spend_secondary; })) {
        points_spent = cast.secondary;
        cast.secondary = 0;
    }

    std::vector<ObjectGuid> hit;
    auto note_hit = [&](const Entity& e) {
        if (std::find(hit.begin(), hit.end(), e.guid()) == hit.end()) hit.push_back(e.guid());
    };

    // Aura effects make ONE aura per target with the amount of each effect.
    std::vector<ObjectGuid> aura_targets;
    for (const auto& effect : spell.effects) {
        if (effect.type != EffectType::apply_aura) continue;
        for (Entity* t : effect_targets(caster, spell, effect, target, point)) {
            if (std::find(aura_targets.begin(), aura_targets.end(), t->guid()) == aura_targets.end()) aura_targets.push_back(t->guid());
        }
    }
    for (const auto& effect : spell.effects) {
        if (effect.type == EffectType::apply_aura) continue;
        for (Entity* t : effect_targets(caster, spell, effect, target, point)) {
            apply_effect(caster, spell, effect, *t, points_spent);
            note_hit(*t);
        }
    }
    for (ObjectGuid guid : aura_targets) {
        Entity* t = world_.find_entity(guid);
        if (!t) continue;
        std::array<std::int32_t, kMaxEffects> amounts{};
        for (std::size_t i = 0; i < spell.effects.size(); ++i) {
            if (spell.effects[i].type == EffectType::apply_aura) amounts[i] = effect_value(caster, spell, spell.effects[i], *t);
        }
        if (add_aura(*t, spell, caster.guid(), is_player(caster), amounts, 0)) note_hit(*t);
    }
    if (spell.is_negative()) {
        for (ObjectGuid guid : hit) provoke(caster, guid);
        for (ObjectGuid guid : aura_targets) provoke(caster, guid);  // also if the aura did not stick
    }

    if (spell.has(attr_sitting)) {  // after SpellCast, which stands the caster up (03)
        if (auto* stats = world_.services().get<IUnitStats>()) stats->sit_down(caster);
    }

    // Acting breaks the caster's auras that end on casting (stealth, invisibility).
    if (!triggered) {
        remove_auras_if(caster, [&](const Aura& a) {
            return a.spell != &spell && (a.spell->aura_interrupt_flags & aura_interrupt_on_cast) != 0;
        });
    }

    if (!triggered || !spell.has(attr_passive)) {
        ByteBuffer b;
        b.write_u64(caster.guid().raw);
        b.write_u32(cast_id);
        b.write_u32(spell.spell_id);
        b.write_u8(static_cast<std::uint8_t>(std::min<std::size_t>(hit.size(), 255)));
        for (std::size_t i = 0; i < hit.size() && i < 255; ++i) b.write_u64(hit[i].raw);
        send_to_viewers(caster, {Opcode::SMSG_SPELL_GO, std::move(b)}, true);
    }
    // After its effects: what the spell sets off helps the next one, not itself.
    if (!triggered && !spell.has(attr_item)) run_procs(caster, ProcEvent::cast, spell.spell_id, target_guid.empty() ? nullptr : world_.find_entity(target_guid));
}

// A hostile spell is an attack even if it does no damage (roots, interrupts...):
// the creature gets its caster on the threat table, and 08 reacts to that. It
// also gives the loot right (05 R18), unless the creature is immune.
void Spells::provoke(Entity& caster, ObjectGuid target) {
    auto* combat = world_.services().get<ICombat>();
    Entity* unit = world_.find_entity(target);
    if (!combat || !unit || unit == &caster || is_player(*unit) || !alive(*unit) || !alive(caster)) return;
    combat->add_threat(*unit, caster, 0.0f);
    if (!immune_to_harm(*unit)) combat->claim_tap(*unit, caster);
}

// ----------------------------------------------------------- targets ---

std::vector<Entity*> Spells::effect_targets(Entity& caster, const SpellTemplate& spell, const SpellEffect& effect, Entity* target,
                                            const Position& point) {
    std::vector<Entity*> out;
    const bool negative = spell.is_negative();
    auto wanted = [&](Entity& e) {
        if (!alive(e)) return false;
        return negative ? hostile(caster, e) && !is_evading(e) : !hostile(caster, e);
    };
    auto around = [&](const Position& centre) {
        std::vector<Entity*> found;
        if (auto* vis = world_.services().get<IVisibility>()) {
            found = vis->entities_near(centre, effect.radius + 1.0f);
        } else {
            world_.for_each_player([&](Player& p) { found.push_back(&p); });
            world_.for_each_creature([&](Creature& c) { found.push_back(&c); });
        }
        for (Entity* e : found) {
            if (e->position.map_id != centre.map_id) continue;
            if (centre_distance(e->position, centre) - e->radius > effect.radius) continue;
            if (wanted(*e)) out.push_back(e);
            if (effect.max_targets && out.size() >= effect.max_targets) break;
        }
    };

    switch (effect.target) {
        case EffectTarget::target:
            if (target) out.push_back(target);
            else if (spell.target_type == TargetType::self) out.push_back(&caster);
            break;
        case EffectTarget::caster: out.push_back(&caster); break;
        case EffectTarget::area_around_caster: around(caster.position); break;
        case EffectTarget::area_around_target: around(target ? target->position : point); break;
        case EffectTarget::area_at_point:
        case EffectTarget::cone:   // v0.1: a circle around the point
        case EffectTarget::chain:  // v0.1: a circle around the target
            around(target ? target->position : point);
            break;
        case EffectTarget::party_in_radius: {
            out.push_back(&caster);
            auto* social = world_.services().get<ISocial>();
            auto* player = dynamic_cast<Player*>(&caster);
            if (social && player) {
                if (const auto group = social->group_id(*player)) {
                    for (ObjectGuid member : social->group_members(group)) {
                        Player* other = world_.find_player(member);
                        if (!other || other == player || !alive(*other)) continue;
                        if (other->position.map_id == caster.position.map_id && distance(caster, *other) <= effect.radius) out.push_back(other);
                    }
                }
            }
            break;
        }
    }
    return out;
}

// R3: base + per level x (min(level, max) - spell level) + coefficient x stat + die.
std::int32_t Spells::effect_value(const Entity& caster, const SpellTemplate& spell, const SpellEffect& effect, const Entity& target) {
    const int level = std::min<int>(level_of(caster), spell.max_level);
    double value = effect.base_points + effect.points_per_level * std::max(0, level - spell.spell_level);
    if (auto* stats = world_.services().get<IUnitStats>()) {
        if (effect.ap_coef != 0.0f) value += effect.ap_coef * stats->stat(caster, Stat::strength);
        if (effect.sp_coef != 0.0f) value += effect.sp_coef * (stats->stat(caster, Stat::intellect) + stats->derived(caster).spell_power);
        if (effect.attack_power_coef != 0.0f) {
            const auto* player = dynamic_cast<const Player*>(&caster);
            const auto derived = stats->derived(caster);
            value += effect.attack_power_coef * (player && player->class_id == kHunter ? derived.ranged_attack_power : derived.attack_power);
        }
        if (effect.pct_of_max_health) value = stats->max_health(target) * value / 100.0;
    }
    value += random_upto(effect.die_sides);
    return static_cast<std::int32_t>(std::lround(value));
}

// ----------------------------------------------------------- effects ---

void Spells::apply_effect(Entity& caster, const SpellTemplate& spell, const SpellEffect& effect, Entity& target, std::uint8_t points_spent) {
    auto* stats = world_.services().get<IUnitStats>();
    switch (effect.type) {
        case EffectType::school_damage:
        case EffectType::weapon_damage: {
            double amount = effect_value(caster, spell, effect, target);
            if (points_spent) amount *= points_spent;
            if (!world_.services().get<ICombat>()) {  // 05 applies them to all damage, also swings and ticks
                amount = amount * (100 + aura_modifier(caster, AuraModifier::damage_done_pct)) / 100.0;
                amount = amount * (100 + aura_modifier(target, AuraModifier::damage_taken_pct)) / 100.0;
            }
            const DamageSchool school = effect.type == EffectType::weapon_damage ? DamageSchool::physical : spell.school;
            const double crit = amount > 0 ? crit_multiplier(caster, spell, school == DamageSchool::physical) : 1.0;
            if (amount > 0) deal_damage(caster, target, static_cast<std::uint32_t>(std::lround(amount * crit)), school, spell.spell_id, crit > 1.0);
            break;
        }
        case EffectType::heal: {
            double amount = effect_value(caster, spell, effect, target);
            amount = amount * (100 + aura_modifier(caster, AuraModifier::healing_done_pct)) / 100.0;
            if (amount > 0) amount *= crit_multiplier(caster, spell, false);
            if (amount > 0) heal(caster, target, static_cast<std::uint32_t>(std::lround(amount)), spell.spell_id);
            break;
        }
        case EffectType::energize:
            if (stats && (effect.misc == 0 || static_cast<std::int32_t>(stats->power_type(target)) == effect.misc))
                stats->modify_power(target, effect_value(caster, spell, effect, target));
            break;
        case EffectType::add_secondary: {
            auto& cast = caster.get_or_add<CastState>();
            const int value = cast.secondary + effect_value(caster, spell, effect, target);
            cast.secondary = static_cast<std::uint8_t>(std::clamp(value, 0, static_cast<int>(kMaxSecondary)));
            break;
        }
        case EffectType::spend_secondary: break;  // handled in execute()
        case EffectType::interrupt: {
            auto* cast = target.get<CastState>();
            if (!cast || !cast->casting || !(cast->casting->spell->interrupt_flags & interrupt_on_interrupt)) break;
            const auto school = static_cast<std::size_t>(cast->casting->spell->school);
            cast->school_locked_until[school] = world_.now_ms() + static_cast<std::uint64_t>(std::max(0, effect.base_points));
            fail_cast(target, SpellFailReason::SPELL_FAILED_INTERRUPTED, true);
            break;
        }
        case EffectType::dispel: dispel(caster, target, effect.misc, std::max(1, effect.base_points)); break;
        case EffectType::dispel_mechanic:
            remove_auras_if(target, [&](const Aura& a) { return a.spell->mechanic != Mechanic::none && (effect.misc >> static_cast<int>(a.spell->mechanic)) & 1; });
            break;
        case EffectType::threat:
        case EffectType::taunt:
            if (auto* combat = world_.services().get<ICombat>(); combat && !is_player(target))
                combat->add_threat(target, caster, static_cast<float>(effect_value(caster, spell, effect, target)));
            break;
        case EffectType::charge: {
            const float dx = target.position.x - caster.position.x, dy = target.position.y - caster.position.y;
            const float d = std::hypot(dx, dy);
            if (d <= 0.0f) break;
            const float stop = caster.radius + target.radius + 0.1f;
            Position to = caster.position;
            to.x = target.position.x - dx / d * stop;
            to.y = target.position.y - dy / d * stop;
            if (auto* vis = world_.services().get<IVisibility>()) vis->relocate(caster, to);
            else caster.position = to;
            break;
        }
        case EffectType::leap: {
            float fx = 0, fy = 0;
            facing_vector(caster.position.facing, fx, fy);
            auto* terrain = world_.services().get<ITerrain>();
            Position to = caster.position;
            for (float step = 0.25f; step <= static_cast<float>(effect.base_points) + 0.001f; step += 0.25f) {
                const float x = caster.position.x + fx * step, y = caster.position.y + fy * step;
                if (terrain && !terrain->is_walkable(caster.position.map_id, x, y)) break;  // collision with the terrain
                to.x = x;
                to.y = y;
            }
            if (auto* vis = world_.services().get<IVisibility>()) vis->relocate(caster, to);
            else caster.position = to;
            break;
        }
        case EffectType::resurrect:
            if (auto* death = world_.services().get<IDeath>()) {
                if (auto* player = dynamic_cast<Player*>(&target)) death->resurrect(*player, std::clamp(effect.base_points, 1, 100) / 100.0f);
            }
            break;
        case EffectType::learn_spell:
            if (auto* player = dynamic_cast<Player*>(&target)) learn(*player, effect.trigger_spell_id, LearnSource::item, true);
            break;
        case EffectType::trigger_spell:
            if (const SpellTemplate* triggered = book_.find(effect.trigger_spell_id)) execute(caster, *triggered, &target, target.position, 0, true);
            break;
        case EffectType::apply_aura:  // handled in execute()
        case EffectType::summon:      // v0.2 (pets): validate() refuses it, like script
        case EffectType::script:
        case EffectType::none: break;
    }
}

}  // namespace tf::spells
