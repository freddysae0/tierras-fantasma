// Shared setup for the tests of system 06: a TestWorld with the test spells of
// tests/data/s06_spells/ and fakes of the systems 06 talks to (03, 05, 08, 11, 17).
#pragma once

#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s06_spells.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s11_money.hpp"
#include "game/core/contracts/s17_zones.hpp"
#include "game/systems/s06_spells/spells.hpp"
#include "tests/support/test_world.hpp"
#include "tests/tf_test.hpp"

#include <filesystem>
#include <memory>
#include <unordered_map>

namespace tf::test::s06 {

inline std::string test_data_config(const std::string& extra = "") {
    const auto dir = std::filesystem::path(TF_DATA_DIR).parent_path() / "src/game/systems/s06_spells/tests/data";
    return "World.DataDir = " + dir.generic_string() + "\nSpells.RandomSeed = 7\n" + extra;
}

// IUnitStats: health and power per unit, every unit 1000 health / 100 mana by default.
class FakeStats final : public IUnitStats {
public:
    struct Unit {
        std::int32_t health = 1000, max_health = 1000;
        std::int32_t power = 100, max_power = 100;
        PowerType power_type = PowerType::mana;
        std::uint32_t recalculations = 0;
        DerivedStats derived;
        bool sitting = false;
    };
    std::unordered_map<std::uint64_t, Unit> units;
    Unit& of(const Entity& e) { return units[e.guid().raw]; }
    const Unit& of(const Entity& e) const { return const_cast<FakeStats*>(this)->units[e.guid().raw]; }

    std::uint32_t health(const Entity& u) const override { return static_cast<std::uint32_t>(of(u).health); }
    std::uint32_t max_health(const Entity& u) const override { return static_cast<std::uint32_t>(of(u).max_health); }
    bool is_alive(const Entity& u) const override { return of(u).health > 0; }
    std::int32_t modify_health(Entity& u, std::int32_t delta) override {
        auto& unit = of(u);
        const auto before = unit.health;
        unit.health = std::clamp(unit.health + delta, 0, unit.max_health);
        return unit.health - before;
    }
    void set_health(Entity& u, std::uint32_t value) override { of(u).health = static_cast<std::int32_t>(value); }
    PowerType power_type(const Entity& u) const override { return of(u).power_type; }
    std::uint32_t power(const Entity& u) const override { return static_cast<std::uint32_t>(of(u).power); }
    std::uint32_t max_power(const Entity& u) const override { return static_cast<std::uint32_t>(of(u).max_power); }
    std::int32_t modify_power(Entity& u, std::int32_t delta) override {
        auto& unit = of(u);
        const auto before = unit.power;
        unit.power = std::clamp(unit.power + delta, 0, unit.max_power);
        return unit.power - before;
    }
    std::uint32_t stat(const Entity&, Stat) const override { return 0; }
    std::uint32_t armor(const Entity&) const override { return 0; }
    void recalculate(Entity& u) override { ++of(u).recalculations; }
    DerivedStats derived(const Entity& u) const override { return of(u).derived; }
    bool is_sitting(const Entity& u) const override { return of(u).sitting; }
    void stand_up(Entity& u) override { of(u).sitting = false; }
    void sit_down(Entity& u) override { of(u).sitting = true; }
};

// ICombat as 05 behaves: damage auras and shields from 06, then health, then DamageDealt.
class FakeCombat final : public ICombat {
public:
    FakeCombat(World& world, FakeStats& stats) : world_(world), stats_(stats) {}
    bool fighting = false;
    bool truce = false;  // nobody may attack anybody, as in a safe zone

    std::uint32_t deal_damage(Entity& attacker, Entity& victim, std::uint32_t amount, DamageSchool school, std::uint32_t spell_id, bool critical = false,
                              bool = false) override {
        if (auto* spells = world_.services().get<ISpells>()) {
            amount = amount * static_cast<std::uint32_t>(100 + spells->aura_modifier(attacker, ISpells::AuraModifier::damage_done_pct)) / 100;
            amount = amount * static_cast<std::uint32_t>(100 + spells->aura_modifier(victim, ISpells::AuraModifier::damage_taken_pct)) / 100;
            amount = spells->absorb_damage(victim, amount, school);
        }
        const auto applied = static_cast<std::uint32_t>(-stats_.modify_health(victim, -static_cast<std::int32_t>(amount)));
        world_.events().publish(DamageDealt{attacker.guid(), victim.guid(), applied, school, spell_id, critical});
        return applied;
    }
    std::uint32_t heal(Entity& healer, Entity& target, std::uint32_t amount, std::uint32_t spell_id) override {
        const auto applied = static_cast<std::uint32_t>(stats_.modify_health(target, static_cast<std::int32_t>(amount)));
        world_.events().publish(HealingDone{healer.guid(), target.guid(), applied, spell_id});
        return applied;
    }
    bool in_combat(const Entity&) const override { return fighting; }
    bool can_attack(const Entity& a, const Entity& b) const override {
        auto faction = [](const Entity& e) {
            if (auto* p = dynamic_cast<const Player*>(&e)) return p->faction;
            if (auto* c = dynamic_cast<const Creature*>(&e)) return c->faction;
            return Faction::none;
        };
        if (truce || a.guid() == b.guid()) return false;
        return faction(a) != faction(b) || faction(a) == Faction::none;
    }
    void add_threat(Entity&, const Entity&, float amount) override { threat += amount; }
    ObjectGuid top_threat(const Entity&) const override { return {}; }
    float threat = 0;

private:
    World& world_;
    FakeStats& stats_;
};

class FakeMoney final : public IMoney {
public:
    std::uint64_t copper = 0;
    std::uint64_t money(const Player&) const override { return copper; }
    bool modify_money(Player&, std::int64_t delta, MoneyReason) override {
        if (delta < 0 && static_cast<std::uint64_t>(-delta) > copper) return false;
        copper = static_cast<std::uint64_t>(static_cast<std::int64_t>(copper) + delta);
        return true;
    }
};

class FakeCreatures final : public ICreatures {
public:
    std::unordered_map<std::uint32_t, CreatureInfo> templates;
    const CreatureInfo* info(std::uint32_t entry) const override {
        auto it = templates.find(entry);
        return it == templates.end() ? nullptr : &it->second;
    }
    Creature* spawn(std::uint32_t, const Position&) override { return nullptr; }
    void despawn(ObjectGuid) override {}
    bool has_npc_flag(const Creature& c, NpcFlag flag) const override {
        const auto* i = info(c.entry);
        return i && (i->npc_flags & static_cast<std::uint32_t>(flag)) != 0;
    }
    bool can_interact(const Player& player, const Creature& npc, NpcFlag flag) const override {  // simplified
        return has_npc_flag(npc, flag) && std::abs(npc.position.x - player.position.x) <= 4.0f;
    }
};

class FakeZones final : public IZones {
public:
    bool resting = true;
    const ZoneInfo* zone_at(const Position&) const override { return nullptr; }
    bool is_rest_area(const Position&) const override { return resting; }
    bool pvp_allowed(const Player&, const Player&) const override { return true; }
    bool teleport(Player&, const Position&) override { return false; }
};

// The world of a spells test: system 06 with test data, fakes and helpers.
struct SpellsWorld {
    TestWorld tw;
    std::shared_ptr<FakeStats> stats = std::make_shared<FakeStats>();
    std::shared_ptr<FakeCombat> combat;
    std::shared_ptr<FakeMoney> money = std::make_shared<FakeMoney>();
    std::shared_ptr<FakeCreatures> creatures = std::make_shared<FakeCreatures>();
    std::shared_ptr<FakeZones> zones = std::make_shared<FakeZones>();

    explicit SpellsWorld(const std::string& extra_config = "") : tw({"s06_spells"}, test_data_config(extra_config)) {
        combat = std::make_shared<FakeCombat>(tw.world(), *stats);
        auto& services = tw.world().services();
        services.provide<IUnitStats>(stats);
        services.provide<ICombat>(combat);
        services.provide<IMoney>(money);
        services.provide<ICreatures>(creatures);
        services.provide<IZones>(zones);
    }

    ISpells& spells() { return *tw.world().services().get<ISpells>(); }

    // A mage (class 7) of the Seal, level `level`, at (x, 0).
    Player& mage(FakeClient& client, const std::string& name, float x = 0.0f, std::uint8_t level = 1, Faction faction = Faction::seal) {
        PlayerSpec spec;
        spec.name = name;
        spec.class_id = 7;
        spec.race_id = 1;
        spec.level = level;
        spec.faction = faction;
        spec.position.x = x;
        Player& p = tw.spawn_player(client, spec);
        tw.world().events().publish(PlayerEnteredWorld{p.guid(), true});
        client.take_received();
        return p;
    }

    Creature& creature(float x, std::uint32_t entry = 1, std::uint8_t level = 1) {
        auto& world = tw.world();
        auto c = std::make_unique<Creature>(ObjectGuid::make(GuidType::creature, world.next_counter(GuidType::creature)));
        c->entry = entry;
        c->level = level;
        c->position.x = x;
        return world.add_creature(std::move(c));
    }

    void cast(FakeClient& client, std::uint32_t spell_id, ObjectGuid target, std::uint32_t cast_id = 1) {
        client.send(Opcode::CMSG_CAST_SPELL, [&](ByteBuffer& b) {
            b.write_u32(cast_id);
            b.write_u32(spell_id);
            b.write_u64(target.raw);
            b.write_f32(0.0f);
            b.write_f32(0.0f);
        });
        tw.tick();
    }
};

// Reads the reason of the first SMSG_SPELL_FAILED (0xFF if none).
inline std::uint8_t failure_reason(FakeClient& client) {
    auto packet = client.expect(Opcode::SMSG_SPELL_FAILED);
    if (!packet) return 0xFF;
    ByteBuffer copy(std::span(packet->payload.data()));
    copy.read_u64();
    copy.read_u32();
    copy.read_u32();
    return copy.read_u8().value_or(0xFF);
}

inline std::uint8_t reason(SpellFailReason r) { return static_cast<std::uint8_t>(r); }

}  // namespace tf::test::s06
