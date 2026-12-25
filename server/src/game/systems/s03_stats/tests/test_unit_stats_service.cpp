// IUnitStats for players and creatures: totals, recalculation with gear and
// auras, level up (docs/sistemas/03-atributos-y-recursos.md).
#include "common/metrics.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s03_stats/tests/s03_fakes.hpp"
#include "tests/support/test_world.hpp"
#include "tests/tf_test.hpp"

#include <cmath>

using namespace tf;
using namespace tf::s03::test;

namespace {

constexpr std::uint8_t kMainHand = 14;

IUnitStats& stats_of(test::TestWorld& tw) {
    auto* stats = tw.world().services().get<IUnitStats>();
    if (!stats) throw std::runtime_error("IUnitStats not provided");
    return *stats;
}

}  // namespace

TF_TEST(s03_service_is_provided) {
    test::TestWorld tw({"s03_stats"});
    TF_CHECK(tw.installed_ok());
    TF_CHECK(tw.world().services().get<IUnitStats>() != nullptr);
}

// Case 1: human warrior level 1 without gear.
TF_TEST(s03_service_human_warrior_level_1) {
    test::TestWorld tw({"s03_stats"});
    auto client = tw.connect();
    auto& player = tw.spawn_player(client, {.race_id = 1, .class_id = 1, .level = 1});
    auto& stats = stats_of(tw);
    TF_CHECK_EQ(stats.max_health(player), 100u);
    TF_CHECK_EQ(stats.health(player), 100u);
    TF_CHECK(stats.is_alive(player));
    TF_CHECK_EQ(stats.stat(player, Stat::spirit), 19u);
    TF_CHECK_EQ(stats.stat(player, Stat::strength), 23u);
    TF_CHECK(stats.power_type(player) == PowerType::rage);
    TF_CHECK_EQ(stats.max_power(player), 100u);
    TF_CHECK_EQ(stats.power(player), 0u);         // rage starts at 0
    TF_CHECK_EQ(stats.armor(player), 2u * 20u);   // 2 x Agility, no gear
    const auto d = stats.derived(player);
    TF_CHECK_EQ(d.attack_power, 2u * 23u + 2u - 20u);
    TF_CHECK(d.crit_melee > 5.0f);
    TF_CHECK(d.parry == 0.0f);  // parry needs a melee weapon
    TF_CHECK(d.crit_spell == 0.0f);  // spell crit only for mana classes
}

TF_TEST(s03_service_mana_classes_start_full_and_energy_at_max) {
    test::TestWorld tw({"s03_stats"});
    auto c1 = tw.connect();
    auto& priest = tw.spawn_player(c1, {.name = "Cura", .race_id = 1, .class_id = 5});
    auto c2 = tw.connect();
    auto& rogue = tw.spawn_player(c2, {.name = "Sombra", .race_id = 1, .class_id = 4});
    auto& stats = stats_of(tw);
    TF_CHECK(stats.power_type(priest) == PowerType::mana);
    TF_CHECK_EQ(stats.max_power(priest), 110u + 20u + 15u * 4u);  // Intellect 24
    TF_CHECK_EQ(stats.power(priest), stats.max_power(priest));
    TF_CHECK(stats.power_type(rogue) == PowerType::energy);
    TF_CHECK_EQ(stats.power(rogue), 100u);
    TF_CHECK(stats.secondary_power_type(rogue) == SecondaryPower::advantage);
    TF_CHECK_EQ(stats.modify_secondary_power(rogue, 9), 5);  // max 5
    TF_CHECK_EQ(stats.secondary_power(rogue), 5u);
}

TF_TEST(s03_service_modify_health_and_power_clamp) {
    test::TestWorld tw({"s03_stats"});
    auto client = tw.connect();
    auto& player = tw.spawn_player(client);
    auto& stats = stats_of(tw);
    TF_CHECK_EQ(stats.modify_health(player, -30), -30);
    TF_CHECK_EQ(stats.health(player), 70u);
    TF_CHECK_EQ(stats.modify_health(player, 500), 30);
    TF_CHECK_EQ(stats.modify_health(player, -500), -100);
    TF_CHECK(!stats.is_alive(player));
    stats.set_health(player, 1000);
    TF_CHECK_EQ(stats.health(player), 100u);
    TF_CHECK_EQ(stats.modify_power(player, 120), 100);
    TF_CHECK_EQ(stats.modify_power(player, -30), -30);
    TF_CHECK_EQ(stats.power(player), 70u);
}

// Case 13: changing a Stamina item in combat keeps the percentage and never raises health.
TF_TEST(s03_recalc_gear_keeps_percentage_and_never_heals_in_combat) {
    test::TestWorld tw({"s03_stats"});
    auto combat = provide_fake<FakeCombat, ICombat>(tw.world());
    auto items = provide_fake<FakeItems, IItems>(tw.world());
    auto inventory = provide_fake<FakeInventory, IInventory>(tw.world());
    auto client = tw.connect();
    auto& player = tw.spawn_player(client);
    auto& stats = stats_of(tw);
    stats.set_health(player, 50);

    UnitStatBonuses helmet;
    helmet.primary[static_cast<int>(Stat::stamina)] = 10;
    helmet.armor = 30;
    items->bonuses[100] = helmet;
    inventory->equipped[0] = 100;

    combat->fighting = true;
    tw.world().events().publish(ItemEquipped{player.guid(), 0, 100});
    TF_CHECK_EQ(stats.max_health(player), 60u + 20u + 10u * 12u);  // Stamina 32
    TF_CHECK_EQ(stats.health(player), 50u);                        // 25 % would be 50 -> min(100, 50)
    TF_CHECK_EQ(stats.armor(player), 40u + 30u);
    TF_CHECK_EQ(stats.stat(player, Stat::stamina), 32u);

    combat->fighting = false;
    inventory->equipped.clear();
    tw.world().events().publish(ItemUnequipped{player.guid(), 0, 100});
    TF_CHECK_EQ(stats.max_health(player), 100u);
    TF_CHECK_EQ(stats.health(player), 25u);  // 50/200 = 25 % of 100

    inventory->equipped[0] = 100;
    stats.recalculate(player);               // 10 calls it directly too
    TF_CHECK_EQ(stats.health(player), 50u);  // out of combat: 25 % of 200
}

TF_TEST(s03_recalc_weapons_and_shields_enable_parry_and_block) {
    test::TestWorld tw({"s03_stats"});
    auto items = provide_fake<FakeItems, IItems>(tw.world());
    auto inventory = provide_fake<FakeInventory, IInventory>(tw.world());
    auto client = tw.connect();
    auto& player = tw.spawn_player(client);
    auto& stats = stats_of(tw);
    TF_CHECK(stats.derived(player).parry == 0.0f);
    UnitStatBonuses sword;
    sword.weapon_speed_ms = 2600;
    sword.ratings[static_cast<int>(CombatRating::crit_melee)] = 46;
    UnitStatBonuses shield;
    shield.shield = true;
    shield.block_value = 10;
    items->bonuses[1] = sword;
    items->bonuses[2] = shield;
    inventory->equipped[14] = 1;
    inventory->equipped[15] = 2;
    stats.recalculate(player);
    const auto d = stats.derived(player);
    TF_CHECK(d.parry == 5.0f);
    TF_CHECK(d.block == 5.0f);
    TF_CHECK_EQ(d.block_value, 10u + 23u / 2u);
    TF_CHECK_EQ(d.main_hand_speed_ms, 2600u);
    const float crit_from_rating = stats.rating_to_percent(player, CombatRating::crit_melee, 46);
    TF_CHECK(crit_from_rating > 5.9f && crit_from_rating < 6.1f);  // 46 / 7.67 at level 1
}

// Case 14: an aura of -50 Strength on 23 leaves 0, not negative.
TF_TEST(s03_recalc_auras_never_leave_negative_stats) {
    test::TestWorld tw({"s03_stats"});
    auto spells = provide_fake<FakeSpells, ISpells>(tw.world());
    auto client = tw.connect();
    auto& player = tw.spawn_player(client);
    auto& stats = stats_of(tw);
    spells->modifiers[static_cast<std::uint8_t>(Stat::strength)] = -50;
    spells->modifiers[stat_mod::max_health] = 25;
    tw.world().events().publish(AuraApplied{player.guid(), player.guid(), 7});
    TF_CHECK_EQ(stats.stat(player, Stat::strength), 0u);
    TF_CHECK_EQ(stats.max_health(player), 125u);
    TF_CHECK_EQ(stats.derived(player).attack_power, 0u);
}

TF_TEST(s03_recalc_level_up_fills_health_and_mana) {
    test::TestWorld tw({"s03_stats"});
    auto client = tw.connect();
    auto& mage = tw.spawn_player(client, {.class_id = 7});
    auto& stats = stats_of(tw);
    stats.modify_health(mage, -20);
    stats.modify_power(mage, -50);
    const auto old_max = stats.max_health(mage);
    const auto before = metrics().counter("stats_recalc_total.level_up");
    mage.level = 2;
    tw.world().events().publish(LevelUp{mage.guid(), 1, 2});
    TF_CHECK(stats.max_health(mage) > old_max);
    TF_CHECK_EQ(stats.health(mage), stats.max_health(mage));
    TF_CHECK_EQ(stats.power(mage), stats.max_power(mage));
    TF_CHECK_EQ(metrics().counter("stats_recalc_total.level_up"), before + 1);
}

TF_TEST(s03_creature_init_by_level_and_rank) {
    test::TestWorld tw({"s03_stats"});
    auto& stats = stats_of(tw);
    auto& normal = add_creature(tw.world(), 10);
    auto& elite = add_creature(tw.world(), 10);
    stats.init_creature(normal, 10, 0);
    stats.init_creature(elite, 10, 1);
    TF_CHECK_EQ(stats.max_health(normal), 512u);  // creature_level_stats, level 10
    TF_CHECK_EQ(stats.max_health(elite), 3u * 512u);
    TF_CHECK_EQ(stats.health(elite), stats.max_health(elite));
    TF_CHECK(stats.power_type(normal) == PowerType::none);
    TF_CHECK_EQ(stats.armor(normal), 200u);

    auto& caster = add_creature(tw.world(), 10);
    stats.init_creature(caster, 10, 0, {.health_mod = 0.5f, .mana_mod = 1.0f});
    TF_CHECK_EQ(stats.max_health(caster), 256u);
    TF_CHECK(stats.power_type(caster) == PowerType::mana);
    TF_CHECK_EQ(stats.power(caster), 60u + 25u * 9u);

    // A creature nobody initialised still answers (level 1, normal).
    auto& plain = add_creature(tw.world(), 1);
    TF_CHECK_EQ(stats.max_health(plain), 42u);
}

// The creatures of a dungeon are set to the size of the group (25).
TF_TEST(s03_creature_health_scale_keeps_the_percentage) {
    test::TestWorld tw({"s03_stats"});
    auto& stats = stats_of(tw);
    auto& creature = add_creature(tw.world(), 10);
    stats.init_creature(creature, 10, 0);
    stats.set_health_scale(creature, 0.5f);
    TF_CHECK_EQ(stats.max_health(creature), 256u);
    TF_CHECK_EQ(stats.health(creature), 256u);
    stats.set_health(creature, 128);
    stats.set_health_scale(creature, 2.0f);
    TF_CHECK_EQ(stats.max_health(creature), 1024u);
    TF_CHECK_EQ(stats.health(creature), 512u);
    stats.set_health(creature, 0);
    stats.set_health_scale(creature, 1.0f);
    TF_CHECK_EQ(stats.health(creature), 0u);  // nobody comes back to life
}

TF_TEST(s03_recalc_percentage_auras) {
    test::TestWorld tw({"s03_stats"});
    auto client = tw.connect();
    auto& mage = tw.spawn_player(client, {.race_id = 1, .class_id = 7, .level = 30});
    auto& stats = stats_of(tw);
    const auto armor = stats.armor(mage);
    const auto before = stats.derived(mage);
    auto spells = provide_fake<FakeSpells, ISpells>(tw.world());
    spells->percents = {{ISpells::AuraModifier::armor_pct, 50}, {ISpells::AuraModifier::crit_pct, 5}, {ISpells::AuraModifier::haste_pct, 20}};
    stats.recalculate(mage);
    TF_CHECK_EQ(stats.armor(mage), armor * 3 / 2);
    TF_CHECK(std::abs(stats.derived(mage).crit_spell - before.crit_spell - 5.0f) < 0.01f);
    TF_CHECK(std::abs(stats.derived(mage).crit_melee - before.crit_melee - 5.0f) < 0.01f);
    TF_CHECK(std::abs(stats.combat_chances(mage).haste_pct - 20.0f) < 0.01f);
}

TF_TEST(s03_recalc_percentage_of_a_primary_stat) {
    test::TestWorld tw({"s03_stats"});
    auto client = tw.connect();
    auto& mage = tw.spawn_player(client, {.race_id = 1, .class_id = 7, .level = 30});
    auto& stats = stats_of(tw);
    const auto stamina = stats.stat(mage, Stat::stamina), strength = stats.stat(mage, Stat::strength);
    const auto health = stats.max_health(mage);
    auto spells = provide_fake<FakeSpells, ISpells>(tw.world());
    spells->modifiers = {{static_cast<std::uint8_t>(Stat::stamina), 20}};
    spells->stat_pcts = {{static_cast<std::uint8_t>(Stat::stamina), 50}};
    stats.recalculate(mage);
    TF_CHECK_EQ(stats.stat(mage, Stat::stamina), (stamina + 20) * 3 / 2);  // the percentage also counts the flat bonuses
    TF_CHECK_EQ(stats.stat(mage, Stat::strength), strength);
    TF_CHECK(stats.max_health(mage) > health);
}

TF_TEST(s03_regen_percentage_aura_for_mana_and_energy) {
    test::TestWorld tw({"s03_stats"});
    auto spells = provide_fake<FakeSpells, ISpells>(tw.world());
    auto combat = provide_fake<FakeCombat, ICombat>(tw.world());
    combat->fighting = true;  // only the base part of mana, no sitting
    auto gained = [&](std::uint8_t class_id, std::int32_t pct) {
        spells->percents = {{ISpells::AuraModifier::power_regen_pct, pct}};
        auto client = tw.connect();
        auto& player = tw.spawn_player(client, {.name = "R" + std::to_string(class_id) + std::to_string(pct), .race_id = 1, .class_id = class_id, .level = 60});
        auto& stats = stats_of(tw);
        stats.recalculate(player);
        stats.modify_power(player, -static_cast<std::int32_t>(stats.power(player)));
        tw.advance(std::chrono::milliseconds(4000));
        return stats.power(player);
    };
    const auto mana = gained(7, 0), energy = gained(4, 0);
    TF_CHECK(mana > 0 && energy > 0);
    TF_CHECK(gained(7, 100) >= mana * 2 - 2);
    TF_CHECK(gained(4, 100) >= energy * 2 - 2);
}
