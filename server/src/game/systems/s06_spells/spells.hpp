// System 06: abilities, talents and auras (docs/sistemas/06-habilidades-talentos-y-auras.md).
//
// The pieces, like Spell/Aura/SpellHistory in the WoW emulators:
//   spells.cpp    casting: validation, cast time, GCD, cooldowns, costs, effects
//   auras.cpp     auras: application rules, ticks, controls, diminishing returns, shields, dispels
//   handlers.cpp  opcodes: cast, cancel, trainer, talents; spellbook packets
//   store.cpp     persistence: character_spell, character_talent, character_aura
//
// Per-entity state lives in components (any Entity can cast and carry auras):
//   CastState     current cast, GCD, cooldowns, school lockouts (players and creatures)
//   AuraState     auras and diminishing returns
//   SpellKnowledge known spells and talents (players only)
#pragma once

#include "common/opcodes.hpp"
#include "game/core/contracts/s06_spells.hpp"
#include "game/core/entity.hpp"
#include "game/systems/s06_spells/spell_data.hpp"

#include <array>
#include <cstdint>
#include <deque>
#include <functional>
#include <map>
#include <optional>
#include <random>
#include <set>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace tf {

class World;
struct Packet;

namespace spells {

constexpr std::size_t kMaxAuras = 32;  // decision 6
constexpr std::uint8_t kMaxSecondary = 5;

enum class LearnSource : std::uint8_t { create = 0, trainer, quest, item, gm };
const char* learn_source_name(LearnSource source);
std::optional<LearnSource> parse_learn_source(std::string_view name);

struct PendingCast {
    const SpellTemplate* spell = nullptr;
    std::uint32_t cast_id = 0;
    ObjectGuid target;
    Position point;
    std::uint64_t ends_at = 0;
};

struct CastState : Component {
    std::optional<PendingCast> casting;
    std::uint64_t gcd_until = 0;
    std::unordered_map<std::uint32_t, std::uint64_t> cooldowns;           // spell_id -> ready at
    std::unordered_map<std::uint32_t, std::uint64_t> category_cooldowns;  // category -> ready at
    std::array<std::uint64_t, 7> school_locked_until{};                   // by DamageSchool
    std::uint8_t secondary = 0;  // Ventaja / Temple (v0.1 kept here; 03 owns it after the merge)
};

struct Aura {
    const SpellTemplate* spell = nullptr;
    ObjectGuid caster;
    std::uint8_t slot = 0;
    std::uint8_t stacks = 1;
    std::uint32_t duration_ms = 0;  // 0 = until removed
    std::uint64_t applied_at = 0;
    std::uint64_t expires_at = 0;   // 0 = never
    std::array<std::int32_t, kMaxEffects> amounts{};     // computed when applied (decision 9)
    std::array<std::uint64_t, kMaxEffects> next_tick{};  // periodic effects
    std::array<std::uint64_t, kMaxEffects> proc_ready{};  // PROC_TRIGGER_SPELL: not again before
    std::uint32_t absorb_left = 0;
    std::uint8_t charges = 0;
    std::uint32_t damage_taken = 0;  // fear and root break at 10 % of max health
};

struct DrEntry {
    std::uint8_t count = 0;
    std::uint64_t last_applied = 0;
};

struct AuraState : Component {
    std::vector<Aura> auras;
    std::map<DrCategory, DrEntry> diminishing;
    std::uint64_t next_fear_step = 0;
};

struct SpellKnowledge : Component {
    std::map<std::uint32_t, LearnSource> known;
    std::array<std::int8_t, kTalentRows> talents{-1, -1, -1, -1, -1, -1};  // column per row, -1 = none
    std::uint64_t talent_changed_at = 0;  // world clock; 0 = never (not persisted, see the spec)
    std::deque<std::uint64_t> recent_casts;  // rate limit
};

struct SpellsSettings {
    std::uint32_t talent_change_cooldown_ms = 30000;
    std::uint32_t dr_reset_ms = 18000;
    std::uint32_t pvp_max_control_ms = 8000;
    std::uint32_t casts_per_second = 10;
    float finish_range_margin = 1.0f;
    std::uint32_t save_aura_min_remaining_ms = 30000;
    std::uint32_t random_seed = 0;  // 0 = random device
};

class Spells final : public ISpells {
public:
    Spells(World& world, SpellBook book, SpellsSettings settings);

    // --- ISpells ---
    bool cast(Entity& caster, std::uint32_t spell_id, ObjectGuid target) override;
    bool apply_aura(Entity& target, std::uint32_t spell_id, ObjectGuid caster, std::uint32_t duration_ms = 0) override;
    void remove_aura(Entity& target, std::uint32_t spell_id) override;
    // 07 calls it when a player dies; the same as reacting to PlayerDied (idempotent).
    void remove_auras_on_death(Entity& unit) override { on_death(unit); }
    bool has_aura(const Entity& target, std::uint32_t spell_id) const override;
    bool knows_spell(const Player& player, std::uint32_t spell_id) const override;
    void learn_spell(Player& player, std::uint32_t spell_id) override;
    std::optional<SpellFailReason> try_cast(Entity& caster, std::uint32_t spell_id, ObjectGuid target) override;
    std::int32_t aura_stat_modifier(const Entity& unit, std::uint8_t stat) const override;
    std::int32_t aura_stat_pct(const Entity& unit, std::uint8_t stat) const override;
    std::uint32_t control_flags(const Entity& unit) const override;
    std::int32_t aura_modifier(const Entity& unit, AuraModifier kind) const override;
    std::uint32_t absorb_damage(Entity& victim, std::uint32_t amount, DamageSchool school) override;
    void send_auras_to(Player& viewer, const Entity& unit) override;
    bool is_casting(const Entity& unit) const override;
    void interrupt_cast(Entity& unit) override;

    // --- used by system.cpp / handlers ---
    const SpellBook& book() const { return book_; }
    const SpellsSettings& settings() const { return settings_; }
    void update();
    void subscribe_events();
    void register_handlers();
    void register_character_part();

    // Learns with a source (trainer, create...). False if unknown or already known.
    bool learn(Player& player, std::uint32_t spell_id, LearnSource source, bool notify);
    void send_spellbook(Player& player);
    void send_talents(Player& player, TalentResult result);
    std::uint8_t unlocked_talent_rows(const Player& player) const;
    TalentResult choose_talent(Player& player, std::uint8_t row, std::uint8_t column);
    TrainerBuyResult buy_from_trainer(Player& player, ObjectGuid npc, std::uint32_t spell_id);
    // Casting from a client: knowledge check + validation + start.
    // nullopt = accepted (started or executed).
    std::optional<SpellFailReason> player_cast(Player& player, std::uint32_t cast_id, std::uint32_t spell_id, ObjectGuid target, Position point);
    void cancel_cast(Entity& caster, std::uint32_t spell_id);
    const Trainer* trainer_for(const Player& player, ObjectGuid npc) const;
    bool cancel_aura(Player& player, std::uint32_t spell_id);

private:
    // casting (spells.cpp)
    std::optional<SpellFailReason> check_cast(Entity& caster, const SpellTemplate& spell, Entity*& target, const Position& point, bool finishing);
    std::optional<SpellFailReason> start_cast(Entity& caster, const SpellTemplate& spell, ObjectGuid target, Position point, std::uint32_t cast_id);
    void execute(Entity& caster, const SpellTemplate& spell, Entity* target, const Position& point, std::uint32_t cast_id, bool triggered);
    void pay_and_start_cooldowns(Entity& caster, const SpellTemplate& spell, bool gcd_already_started);
    void provoke(Entity& caster, ObjectGuid target);
    std::vector<Entity*> effect_targets(Entity& caster, const SpellTemplate& spell, const SpellEffect& effect, Entity* target,
                                        const Position& point);
    std::int32_t effect_value(const Entity& caster, const SpellTemplate& spell, const SpellEffect& effect, const Entity& target);
    void apply_effect(Entity& caster, const SpellTemplate& spell, const SpellEffect& effect, Entity& target, std::uint8_t points_spent);
    void finish_casts();
    void fail_cast(Entity& caster, SpellFailReason reason, bool broadcast);
    std::uint32_t power_cost(const Entity& caster, const SpellTemplate& spell) const;

    // helpers shared by casting and auras
    bool hostile(const Entity& a, const Entity& b) const;
    bool alive(const Entity& unit) const;
    bool is_evading(const Entity& unit) const;  // immune to everything harmful (08, R11)
    // The controls that cannot touch `unit`: bits 1 << Mechanic. The one place
    // that decides it; add_aura and the validation of a cast ask here.
    std::uint32_t immune_mechanics(const Entity& unit) const;
    // The whole aura is refused: it carries a control that the unit is immune to,
    // or it is nothing but a slow.
    bool resists_aura(const Entity& unit, const SpellTemplate& spell, ObjectGuid caster) const;
    float distance(const Entity& a, const Entity& b) const;
    std::uint8_t level_of(const Entity& unit) const;
    std::uint32_t deal_damage(Entity& attacker, Entity& victim, std::uint32_t amount, DamageSchool school, std::uint32_t spell_id,
                              bool critical = false);
    // Rolls the crit of a player's direct damage or heal: x1 or its multiplier (05, R7).
    double crit_multiplier(const Entity& caster, const SpellTemplate& spell, bool physical);
    std::uint32_t heal(Entity& healer, Entity& target, std::uint32_t amount, std::uint32_t spell_id);
    void send_to_viewers(const Entity& source, const Packet& packet, bool include_self);
    void send_to_player(const Entity& unit, Packet packet);
    void apply_passives(Player& player);
    bool knows_or_talent(const Player& player, std::uint32_t spell_id) const;
    std::uint32_t random_upto(std::int32_t sides);

    // auras (auras.cpp)
    bool add_aura(Entity& target, const SpellTemplate& spell, ObjectGuid caster, bool caster_is_player,
                  std::array<std::int32_t, kMaxEffects> amounts, std::uint32_t duration_override);
    void remove_aura_at(Entity& target, std::size_t index);
    void remove_auras_if(Entity& target, const std::function<bool(const Aura&)>& predicate);
    void update_auras();
    void tick_aura(Entity& target, Aura& aura, std::size_t effect_index);
    void step_feared(Entity& unit, AuraState& state);
    void send_aura_update(const Entity& unit, const Aura& aura);
    void send_aura_cleared(const Entity& unit, std::uint8_t slot);
    std::size_t dispel(Entity& caster, Entity& target, std::int32_t dispel_mask, std::int32_t count);
    void on_damage(const DamageDealt& event);
    // Runs the procs of `owner` that this event sets off; `other` is the enemy of the event.
    void run_procs(Entity& owner, ProcEvent event, std::uint32_t spell_id, Entity* other);
    bool cheat_death(Entity& victim);
    void on_death(Entity& unit);
    Packet aura_packet(const Entity& unit, const Aura& aura) const;

    World& world_;
    SpellBook book_;
    SpellsSettings settings_;
    std::mt19937 rng_;
    bool in_proc_ = false;  // what a proc does never sets off another one
    bool ticking_ = false;  // the damage being dealt is a tick
    std::unordered_set<ObjectGuid, ObjectGuidHash> active_;  // entities with auras or a cast in progress
};

}  // namespace spells
}  // namespace tf
