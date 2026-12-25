// Fakes of the systems 03 talks to (05 combat, 06 auras, 09 items, 10 equipment).
#pragma once

#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s06_spells.hpp"
#include "game/core/contracts/s09_items.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/world.hpp"

#include <map>
#include <memory>

namespace tf::s03::test {

struct FakeCombat final : ICombat {
    bool fighting = false;
    std::uint32_t deal_damage(Entity&, Entity&, std::uint32_t amount, DamageSchool, std::uint32_t, bool, bool) override { return amount; }
    std::uint32_t heal(Entity&, Entity&, std::uint32_t amount, std::uint32_t) override { return amount; }
    bool in_combat(const Entity&) const override { return fighting; }
    bool can_attack(const Entity&, const Entity&) const override { return true; }
    void add_threat(Entity&, const Entity&, float) override {}
    ObjectGuid top_threat(const Entity&) const override { return {}; }
};

struct FakeSpells final : ISpells {
    std::map<std::uint8_t, std::int32_t> modifiers;  // stat code -> total aura modifier
    std::map<AuraModifier, std::int32_t> percents;
    std::map<std::uint8_t, std::int32_t> stat_pcts;
    std::int32_t aura_stat_pct(const Entity&, std::uint8_t stat) const override {
        auto it = stat_pcts.find(stat);
        return it == stat_pcts.end() ? 0 : it->second;
    }
    std::int32_t aura_modifier(const Entity&, AuraModifier kind) const override {
        auto it = percents.find(kind);
        return it == percents.end() ? 0 : it->second;
    }
    bool cast(Entity&, std::uint32_t, ObjectGuid) override { return true; }
    bool apply_aura(Entity&, std::uint32_t, ObjectGuid, std::uint32_t) override { return true; }
    void remove_aura(Entity&, std::uint32_t) override {}
    bool has_aura(const Entity&, std::uint32_t) const override { return false; }
    bool knows_spell(const Player&, std::uint32_t) const override { return false; }
    void learn_spell(Player&, std::uint32_t) override {}
    std::int32_t aura_stat_modifier(const Entity&, std::uint8_t stat) const override {
        auto it = modifiers.find(stat);
        return it == modifiers.end() ? 0 : it->second;
    }
};

struct FakeItems final : IItems {
    std::map<std::uint32_t, UnitStatBonuses> bonuses;
    const ItemInfo* info(std::uint32_t) const override { return nullptr; }
    bool can_use(const Player&, std::uint32_t) const override { return true; }
    std::uint64_t next_item_guid() override { return 1; }
    UnitStatBonuses stat_bonuses(std::uint32_t item_id) const override {
        auto it = bonuses.find(item_id);
        return it == bonuses.end() ? UnitStatBonuses{} : it->second;
    }
};

struct FakeInventory final : IInventory {
    std::map<std::uint8_t, std::uint32_t> equipped;  // slot -> item id (same for every player)
    bool can_store(const Player&, std::uint32_t, std::uint32_t) const override { return true; }
    AddItemResult add_item(Player&, std::uint32_t, std::uint32_t count, bool) override { return {true, count}; }
    bool remove_item(Player&, std::uint32_t, std::uint32_t) override { return true; }
    std::uint32_t count_item(const Player&, std::uint32_t) const override { return 0; }
    std::uint32_t free_slots(const Player&) const override { return 16; }
    std::uint32_t equipped_item(const Player&, std::uint8_t slot) const override {
        auto it = equipped.find(slot);
        return it == equipped.end() ? 0 : it->second;
    }
    float average_item_level(const Player&) const override { return 0.0f; }
};

template <class T, class I>
std::shared_ptr<T> provide_fake(World& world) {
    auto fake = std::make_shared<T>();
    world.services().provide<I>(fake);
    return fake;
}

inline Creature& add_creature(World& world, std::uint8_t level) {
    auto creature = std::make_unique<Creature>(ObjectGuid::make(GuidType::creature, world.next_counter(GuidType::creature)));
    creature->level = level;
    return world.add_creature(std::move(creature));
}

}  // namespace tf::s03::test
