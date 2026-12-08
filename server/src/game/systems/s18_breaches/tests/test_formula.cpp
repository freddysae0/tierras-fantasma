// The pure battle formula (docs/sistemas/18-brechas-y-jcj.md: R16, R19-R22,
// R26-R28 and cases 3-8, 13, 17 and 19).
#include "game/systems/s18_breaches/content.hpp"
#include "game/systems/s18_breaches/formula.hpp"
#include "tests/tf_test.hpp"

#include <algorithm>

using namespace tf;
using namespace tf::breaches;

namespace {

Formula v1() {
    ContentStore content(TF_DATA_DIR);
    auto formula = load_formula(content, 1);
    if (!formula) throw std::runtime_error("formula_v1.json does not load");
    return *formula;
}

// v1 without randomness, to reason about exact numbers.
Formula no_luck() {
    Formula f = v1();
    f.constants.roll_range_milli = 0;
    return f;
}

ParticipantInput fighter(std::uint64_t guid, Side side, std::int64_t power = 500, std::uint8_t class_id = 3,
                         std::uint8_t race_id = 1) {
    ParticipantInput p;
    p.guid = guid;
    p.brecha_id = 1;
    p.side = side;
    p.level = 20;
    p.class_id = class_id;  // hunter by default (attack bonus only)
    p.race_id = race_id;
    p.power = power;
    return p;
}

BrechaInput brecha(std::int64_t fortification = 0, Faction owner = Faction::seal) {
    BrechaInput b;
    b.brecha_id = 1;
    b.owner = owner;
    b.category_id = 1;
    b.fortification = fortification;
    b.seed = 12345;
    b.loot_table_win = 11;
    b.loot_table_loss = 22;
    return b;
}

const ParticipantOutcome& outcome_of(const BattleOutput& out, std::uint64_t guid) {
    return *std::find_if(out.participants.begin(), out.participants.end(), [&](auto& p) { return p.guid == guid; });
}

}  // namespace

TF_TEST(s18_formula_contribution_has_diminishing_returns) {
    const auto c = v1().constants;
    const auto weak = contribution(c, 150);
    const auto strong = contribution(c, 1500);
    TF_CHECK(strong > weak);
    TF_CHECK(strong < weak * 10 / 2);  // ten times the power is worth far less than ten times the contribution
    TF_CHECK_EQ(contribution(c, 0), 0);
    TF_CHECK_EQ(participant_power(c, 10, 10), 150);
}

TF_TEST(s18_formula_tie_keeps_the_defender) {
    const Formula f = no_luck();
    BattleInput in;
    in.battle_id = 1;
    auto atk = fighter(1, Side::attack, 500, 10);  // monk: +4 % attack, never falls
    in.participants = {atk};
    const std::int64_t exact = contribution(f.constants, 500) * 1040 / 1000;
    in.brechas = {brecha(exact)};
    auto out = resolve_battle(in, f);
    TF_CHECK_EQ(out.brechas[0].attack_final, out.brechas[0].defense_final);
    TF_CHECK(!out.brechas[0].flipped);
    TF_CHECK(out.brechas[0].new_owner == Faction::seal);

    in.brechas = {brecha(exact - 1)};
    out = resolve_battle(in, f);
    TF_CHECK(out.brechas[0].flipped);
    TF_CHECK(out.brechas[0].new_owner == Faction::veil);
}

TF_TEST(s18_formula_brecha_without_attackers_holds_and_consumes_nothing) {
    BattleInput in;
    in.battle_id = 3;
    in.participants = {fighter(1, Side::defense)};
    in.brechas = {brecha(0)};
    auto out = resolve_battle(in, v1());
    TF_CHECK(!out.brechas[0].flipped);
    const auto& d = outcome_of(out, 1);
    TF_CHECK(!d.contested);
    TF_CHECK(!d.consume_supplies);
    TF_CHECK(!d.fallen);
    TF_CHECK_EQ(d.honor, 0u);
    TF_CHECK_EQ(d.loot_table, 0u);
    TF_CHECK_EQ(d.xp_milli, 50);  // only the minimum participation XP
}

TF_TEST(s18_formula_brecha_without_defenders_relies_on_its_fortification) {
    const Formula f = no_luck();
    BattleInput in;
    in.battle_id = 1;
    in.participants = {fighter(1, Side::attack, 100)};
    in.brechas = {brecha(150 * 1000)};
    auto out = resolve_battle(in, f);
    TF_CHECK_EQ(out.brechas[0].defenders, 0u);
    TF_CHECK_EQ(out.brechas[0].defense_raw, 150 * 1000);
    TF_CHECK(!out.brechas[0].flipped);
}

TF_TEST(s18_formula_supplies_are_capped_at_twenty_percent) {
    const Formula f = no_luck();
    BattleInput in;
    in.battle_id = 1;
    auto a = fighter(1, Side::attack, 500, 10);
    a.supply_bonus_milli = 900;  // a hacked or stacked value: still +20 % at most
    in.participants = {a};
    in.brechas = {brecha(0)};
    auto out = resolve_battle(in, f);
    const std::int64_t players = contribution(f.constants, 500) * 1040 / 1000;
    TF_CHECK_EQ(out.brechas[0].attack_raw, players + players * 200 / 1000);
}

TF_TEST(s18_formula_druid_in_defense_mode_adds_to_the_defense) {
    const Formula f = no_luck();
    BattleInput in;
    in.battle_id = 1;
    auto druid = fighter(2, Side::defense, 500, 9);
    druid.mode = DruidMode::defense;
    in.participants = {fighter(1, Side::attack, 500, 10), druid};
    in.brechas = {brecha(0)};
    auto out = resolve_battle(in, f);
    TF_CHECK_EQ(out.brechas[0].defense_raw, contribution(f.constants, 500) * 1060 / 1000);

    druid.mode = DruidMode::attack;  // attack mode bonus does not apply when defending
    in.participants = {fighter(1, Side::attack, 500, 10), druid};
    out = resolve_battle(in, f);
    TF_CHECK_EQ(out.brechas[0].defense_raw, contribution(f.constants, 500));
}

TF_TEST(s18_formula_warlock_weakens_the_brecha_for_three_cycles) {
    const Formula f = no_luck();
    BattleInput in;
    in.battle_id = 1;
    in.participants = {fighter(1, Side::attack, 100, 8), fighter(2, Side::attack, 100, 8)};
    in.brechas = {brecha(900 * 1000)};
    auto out = resolve_battle(in, f);
    TF_CHECK(!out.brechas[0].flipped);
    TF_CHECK_EQ(out.brechas[0].debuff_set_milli, 100);  // does not stack
    TF_CHECK_EQ(out.brechas[0].debuff_cycles, 3u);

    auto weakened = brecha(900 * 1000);
    weakened.debuff_milli = 100;
    in.brechas = {weakened};
    out = resolve_battle(in, f);
    TF_CHECK_EQ(out.brechas[0].defense_raw, 810 * 1000);
}

TF_TEST(s18_formula_rewards_favour_the_winner_and_halve_the_fallen) {
    const Formula f = no_luck();
    BattleInput in;
    in.battle_id = 1;
    in.participants = {fighter(1, Side::attack, 900, 10), fighter(2, Side::defense, 100, 10)};
    in.brechas = {brecha(0)};
    auto out = resolve_battle(in, f);
    TF_CHECK(out.brechas[0].flipped);
    const auto& winner = outcome_of(out, 1);
    const auto& loser = outcome_of(out, 2);
    TF_CHECK(winner.won && !loser.won);
    TF_CHECK(!winner.fallen && !loser.fallen);  // monks never fall
    TF_CHECK_EQ(winner.xp_milli, 80);
    TF_CHECK_EQ(loser.xp_milli, 50);
    TF_CHECK_EQ(winner.honor, 150u);  // 50 x2 (won) x1.5 (flipped)
    TF_CHECK_EQ(loser.honor, 50u);
    TF_CHECK_EQ(winner.loot_table, 11u);
    TF_CHECK_EQ(loser.loot_table, 22u);
    TF_CHECK(winner.consume_supplies && loser.consume_supplies);

    // Many weak defenders against a strong attack: some fall, and they get half.
    in.participants = {fighter(1, Side::attack, 5000, 1)};
    for (std::uint64_t g = 10; g < 60; ++g) in.participants.push_back(fighter(g, Side::defense, 10, 1));
    out = resolve_battle(in, f);
    int fallen = 0;
    for (const auto& p : out.participants) {
        if (p.fallen) {
            ++fallen;
            TF_CHECK_EQ(p.xp_milli, (p.won ? 80 : 50) / 2);
        }
    }
    TF_CHECK(fallen > 0);
}

TF_TEST(s18_formula_ineligible_participants_count_but_get_nothing) {
    const Formula f = no_luck();
    BattleInput in;
    in.battle_id = 1;
    auto a = fighter(1, Side::attack, 900, 10);
    a.eligible = false;
    in.participants = {a};
    in.brechas = {brecha(0)};
    auto out = resolve_battle(in, f);
    TF_CHECK(out.brechas[0].flipped);  // the choice counted
    const auto& o = outcome_of(out, 1);
    TF_CHECK_EQ(o.xp_milli, 0);
    TF_CHECK_EQ(o.honor, 0u);
    TF_CHECK_EQ(o.loot_table, 0u);
}

TF_TEST(s18_formula_is_deterministic_and_independent_of_input_order) {
    BattleInput in;
    in.battle_id = 9;
    for (std::uint64_t g = 1; g <= 40; ++g) {
        auto p = fighter(g, g % 3 == 0 ? Side::defense : Side::attack, 100 + static_cast<std::int64_t>(g) * 37,
                         static_cast<std::uint8_t>(1 + g % 10), static_cast<std::uint8_t>(1 + g % 8));
        p.brecha_id = 1 + static_cast<std::uint32_t>(g % 2);
        if (p.class_id == 9) p.mode = DruidMode::attack;
        in.participants.push_back(p);
    }
    auto b2 = brecha(300 * 1000, Faction::veil);
    b2.brecha_id = 2;
    b2.seed = 999;
    in.brechas = {brecha(150 * 1000), b2};
    const auto first = resolve_battle(in, v1());
    std::reverse(in.participants.begin(), in.participants.end());
    std::reverse(in.brechas.begin(), in.brechas.end());
    TF_CHECK(resolve_battle(in, v1()) == first);
    for (const auto& b : first.brechas) {
        TF_CHECK(b.roll_attack >= -100 && b.roll_attack <= 100);
        TF_CHECK(b.roll_defense >= -100 && b.roll_defense <= 100);
    }
}

// Case 19: changing a constant of formula_v1.json (or the generator) without
// creating a new version breaks the replay of old battles. These numbers are
// the stored result of a fixed snapshot.
TF_TEST(s18_formula_golden_replay_of_version_1) {
    BattleInput in;
    in.battle_id = 7;
    in.participants = {fighter(1, Side::attack, 640, 1, 5), fighter(2, Side::attack, 300, 4, 6),
                       fighter(3, Side::defense, 520, 2, 2), fighter(4, Side::defense, 210, 6, 1)};
    in.participants[0].supply_bonus_milli = 100;
    in.brechas = {brecha(150 * 1000)};
    in.brechas[0].seed = 0xC0FFEE;
    const auto out = resolve_battle(in, v1());
    const auto& b = out.brechas[0];
    TF_CHECK_EQ(b.attack_raw, 542586);
    TF_CHECK_EQ(b.defense_raw, 626292);
    TF_CHECK_EQ(b.roll_attack, -42);
    TF_CHECK_EQ(b.roll_defense, -60);
    TF_CHECK_EQ(b.attack_final, 519797);
    TF_CHECK_EQ(b.defense_final, 588714);
    TF_CHECK(!b.flipped);
    TF_CHECK(!out.participants[0].fallen && out.participants[1].fallen);
    TF_CHECK(!out.participants[2].fallen && !out.participants[3].fallen);
}
