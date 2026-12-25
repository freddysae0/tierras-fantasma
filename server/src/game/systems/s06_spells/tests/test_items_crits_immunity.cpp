// Spell crits (05, R7), the auras that change stats, resistances and
// immunities, and what the spells of items need (06, "Hechizos de objetos").
#include "game/systems/s06_spells/tests/spells_fixture.hpp"

#include "game/core/game_events.hpp"

using namespace tf;
using namespace tf::test;
using namespace tf::test::s06;
using std::chrono::milliseconds;

namespace {

// Remembers the last blow and whether it was marked as critical.
struct Blows {
    std::uint32_t amount = 0;
    bool critical = false;
    explicit Blows(World& world) {
        world.events().subscribe<DamageDealt>([this](const DamageDealt& e) {
            amount = e.amount;
            critical = e.critical;
        });
    }
};

void always_crits(SpellsWorld& sw, const Entity& unit) {
    auto& d = sw.stats->of(unit).derived;
    d.crit_spell = d.crit_melee = d.crit_ranged = 100.0f;
}

}  // namespace

TF_TEST(spells_crit_damage_and_heal_by_half_and_blows_double) {
    SpellsWorld sw;
    auto client = sw.tw.connect();
    Player& mage = sw.mage(client, "Aldara");
    Creature& target = sw.creature(2.0f);
    Blows blows(sw.tw.world());

    TF_CHECK(sw.spells().cast(mage, 157, target.guid()));
    TF_CHECK_EQ(blows.amount, 100u);
    TF_CHECK(!blows.critical);

    always_crits(sw, mage);
    TF_CHECK(sw.spells().cast(mage, 157, target.guid()));
    TF_CHECK_EQ(blows.amount, 150u);
    TF_CHECK(blows.critical);
    TF_CHECK(sw.spells().cast(mage, 158, target.guid()));  // physical
    TF_CHECK_EQ(blows.amount, 200u);
    TF_CHECK(blows.critical);

    sw.stats->of(mage).health = 500;
    TF_CHECK(sw.spells().cast(mage, 156, mage.guid()));
    TF_CHECK_EQ(sw.stats->of(mage).health, 650);
}

TF_TEST(spells_crit_not_for_creatures_ticks_or_items) {
    SpellsWorld sw;
    auto client = sw.tw.connect();
    Player& mage = sw.mage(client, "Aldara");
    Creature& beast = sw.creature(2.0f);
    always_crits(sw, mage);
    always_crits(sw, beast);
    Blows blows(sw.tw.world());

    TF_CHECK(sw.spells().cast(beast, 157, mage.guid()));
    TF_CHECK_EQ(blows.amount, 100u);
    TF_CHECK(!blows.critical);

    TF_CHECK(sw.spells().cast(mage, 102, beast.guid()));  // 5 every 3 s
    sw.tw.advance(milliseconds(3100));
    TF_CHECK_EQ(blows.amount, 5u);
    TF_CHECK(!blows.critical);

    sw.stats->of(mage).health = 500;
    TF_CHECK(sw.spells().cast(mage, 154, mage.guid()));
    TF_CHECK_EQ(sw.stats->of(mage).health, 600);
}

TF_TEST(spells_stat_pct_and_resistance_auras_reach_03) {
    SpellsWorld sw;
    Creature& unit = sw.creature(0.0f);
    const auto stamina = static_cast<std::uint8_t>(Stat::stamina);
    const auto fire = static_cast<std::uint8_t>(stat_mod::resistance_base + static_cast<int>(DamageSchool::fire) - 1);
    const auto frost = static_cast<std::uint8_t>(stat_mod::resistance_base + static_cast<int>(DamageSchool::frost) - 1);
    TF_CHECK(sw.spells().apply_aura(unit, 150, unit.guid()));
    TF_CHECK_EQ(sw.spells().aura_stat_pct(unit, stamina), 10);
    TF_CHECK_EQ(sw.spells().aura_stat_pct(unit, static_cast<std::uint8_t>(Stat::strength)), 0);
    TF_CHECK_EQ(sw.spells().aura_stat_modifier(unit, stamina), 0);  // a percentage is not a flat bonus
    const auto before = sw.stats->of(unit).recalculations;
    TF_CHECK(sw.spells().apply_aura(unit, 151, unit.guid()));
    TF_CHECK_EQ(sw.stats->of(unit).recalculations, before + 1);
    TF_CHECK_EQ(sw.spells().aura_stat_modifier(unit, fire), 40);
    TF_CHECK_EQ(sw.spells().aura_stat_modifier(unit, frost), 0);
}

TF_TEST(spells_mechanic_immunity_removes_and_refuses) {
    SpellsWorld sw;
    Creature& unit = sw.creature(0.0f);
    Creature& enemy = sw.creature(2.0f);
    TF_CHECK(sw.spells().apply_aura(unit, 110, enemy.guid()));  // FEAR
    TF_CHECK(sw.spells().apply_aura(unit, 153, enemy.guid()));  // slowed, without a mechanic of its own
    TF_CHECK(sw.spells().apply_aura(unit, 152, unit.guid()));
    TF_CHECK(!sw.spells().has_aura(unit, 110));
    TF_CHECK(!sw.spells().has_aura(unit, 153));
    TF_CHECK(!sw.spells().apply_aura(unit, 110, enemy.guid()));
    TF_CHECK(!sw.spells().apply_aura(unit, 153, enemy.guid()));
    TF_CHECK(sw.spells().apply_aura(unit, 107, enemy.guid()));  // STUN is not on its list
    TF_CHECK(sw.spells().apply_aura(unit, 102, enemy.guid()));  // nor plain damage
    sw.spells().remove_aura(unit, 152);
    TF_CHECK(sw.spells().apply_aura(unit, 110, enemy.guid()));
}

TF_TEST(spells_sitting_aura_lasts_while_sitting) {
    SpellsWorld sw;
    auto client = sw.tw.connect();
    Player& mage = sw.mage(client, "Aldara");
    sw.stats->of(mage).power = 0;
    TF_CHECK(!sw.spells().try_cast(mage, 155, {}));
    TF_CHECK(sw.stats->is_sitting(mage));
    sw.tw.advance(milliseconds(3100));
    TF_CHECK_EQ(sw.stats->of(mage).power, 10);
    sw.stats->stand_up(mage);
    sw.tw.advance(milliseconds(3100));
    TF_CHECK(!sw.spells().has_aura(mage, 155));
    TF_CHECK_EQ(sw.stats->of(mage).power, 10);
}

TF_TEST(spells_periodic_energize_only_its_power) {
    SpellsWorld sw;
    auto client = sw.tw.connect();
    Player& mage = sw.mage(client, "Aldara");
    sw.stats->of(mage).power = 0;
    sw.stats->of(mage).power_type = PowerType::rage;
    TF_CHECK(!sw.spells().try_cast(mage, 155, {}));
    sw.tw.advance(milliseconds(3100));
    TF_CHECK_EQ(sw.stats->of(mage).power, 0);
}

// Two things you drink: the last one, even if its number is smaller.
TF_TEST(spells_of_items_the_last_one_replaces_its_group) {
    SpellsWorld sw;
    Creature& unit = sw.creature(0.0f);
    TF_CHECK(!sw.spells().try_cast(unit, 159, {}));
    TF_CHECK(!sw.spells().try_cast(unit, 160, {}));
    TF_CHECK(!sw.spells().has_aura(unit, 159));
    TF_CHECK(sw.spells().has_aura(unit, 160));
}

TF_TEST(spells_try_cast_says_why_not) {
    SpellsWorld sw;
    Creature& unit = sw.creature(0.0f);
    TF_CHECK(sw.spells().try_cast(unit, 424242, {}) == SpellFailReason::SPELL_FAILED_NOT_KNOWN);
    sw.stats->of(unit).health = 0;
    TF_CHECK(sw.spells().try_cast(unit, 154, {}) == SpellFailReason::SPELL_FAILED_CASTER_DEAD);
}
