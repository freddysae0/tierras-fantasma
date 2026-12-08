// Achievements fed by events (20-progresion-extra.md R1-R9), content and
// statistics. Ids are those of server/data/s20_progression/achievements.json.
#include "game/systems/s20_progression/tests/s20_fixture.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::s20;
using namespace tf::s20::test;

TF_TEST(s20_catalog_loads_the_real_data_indexed_by_type_and_target) {
    Fixture f;
    const Catalog& c = f.progression->catalog();
    TF_CHECK(c.achievement(7) != nullptr);
    TF_CHECK_EQ(c.achievement(7)->reward_title_id, 2u);
    TF_CHECK(c.achievement(20)->is_first);
    TF_CHECK(c.achievement(20)->faction == Faction::seal);
    // R8: only the "any" kill criteria, not every achievement.
    TF_CHECK_EQ(c.criteria_for(CriteriaType::kill_creature, 0).size(), 3u);  // 401, 501, 2201
    TF_CHECK_EQ(c.criteria_for(CriteriaType::craft_item, 402).size(), 1u);  // 2401
    TF_CHECK(c.criteria_for(CriteriaType::craft_item, 999).empty());
    TF_CHECK(c.season_at(parse_utc("2026-12-10T00:00:00Z").value_or(0))->id == 1u);
    TF_CHECK(c.season_at(parse_utc("2027-01-26T00:00:00Z").value_or(0))->id == 2u);
    TF_CHECK(c.season_at(parse_utc("2026-11-01T00:00:00Z").value_or(0)) == nullptr);
}

TF_TEST(s20_catalog_rejects_invalid_content) {
    Catalog catalog;
    const auto achievements = nlohmann::json::parse(R"({"achievements": [
        {"id": 1, "name": "A", "reward_title_id": 9, "criteria": [{"id": 10, "type": "teleport_a_lot", "count": 1}]},
        {"id": 2, "name": "B", "criteria": []}
    ]})");
    const auto titles = nlohmann::json::parse(R"({"titles": [{"id": 1, "text_male": "x", "text_female": "y", "position": "middle"}]})");
    const auto seasons = nlohmann::json::parse(R"({"seasons": [
        {"season_id": 1, "starts_at": "2027-01-01T00:00:00Z", "ends_at": "2027-03-01T00:00:00Z"},
        {"season_id": 2, "starts_at": "2027-02-01T00:00:00Z", "ends_at": "2027-04-01T00:00:00Z"},
        {"season_id": 3, "starts_at": "mañana", "ends_at": "2027-04-01T00:00:00Z"}
    ]})");
    const auto errors = catalog.load(achievements, titles, seasons);
    auto mentions = [&](const std::string& text) {
        for (const auto& e : errors) {
            if (e.find(text) != std::string::npos) return true;
        }
        return false;
    };
    TF_CHECK(mentions("position"));
    TF_CHECK(mentions("reward_title_id"));
    TF_CHECK(mentions("teleport_a_lot"));
    TF_CHECK(mentions("al menos un criterio"));
    TF_CHECK(mentions("solapa"));
    TF_CHECK(mentions("season_id 3"));
}

TF_TEST(s20_parse_utc_reads_iso_dates) {
    TF_CHECK_EQ(parse_utc("1970-01-01T00:00:00Z").value_or(-1), std::int64_t{0});
    TF_CHECK_EQ(parse_utc("2027-01-26T00:00:00Z").value_or(-1), std::int64_t{1800921600});
    TF_CHECK(!parse_utc("2027-01-26 00:00:00").has_value());
    TF_CHECK(!parse_utc("2027-13-01T00:00:00Z").has_value());
}

// Spec test 1: "Descubre 10 regiones" counts up and is earned at 10, once (R5).
TF_TEST(s20_achievement_discover_regions_counts_and_is_earned_once) {
    Fixture f;
    auto aldara = f.add("Aldara");
    f.regions(*aldara.player, 9);
    TF_CHECK(!f.earned(*aldara.player, 6));
    TF_CHECK_EQ(f.state(*aldara.player).criteria[601], 9u);
    f.regions(*aldara.player, 1, 10);
    TF_CHECK(f.earned(*aldara.player, 6));
    TF_CHECK_EQ(f.state(*aldara.player).achievements[6].earned_at, f.now);
    TF_CHECK_EQ(f.state(*aldara.player).achievements[6].season_id, 1u);
    TF_CHECK_EQ(aldara.client.count(Opcode::SMSG_ACHIEVEMENT_EARNED), 1u);
    TF_CHECK_EQ(f.progression->achievement_points(*aldara.player), 10u);

    // 40 more: "Trazamapas" (50) gives its title; "Pies inquietos" is not given again (spec test 8).
    aldara.client.take_received();
    f.regions(*aldara.player, 40, 11);
    TF_CHECK(f.earned(*aldara.player, 7));
    TF_CHECK(f.progression->has_title(*aldara.player, 2));
    TF_CHECK_EQ(aldara.client.count(Opcode::SMSG_ACHIEVEMENT_EARNED), 1u);
    TF_CHECK_EQ(aldara.client.count(Opcode::SMSG_TITLE_EARNED), 1u);
    TF_CHECK_EQ(f.progression->statistic(*aldara.player, StatisticId::STAT_REGIONS_DISCOVERED), 50u);
    TF_CHECK_EQ(f.progression->achievement_points(*aldara.player), 35u);
}

TF_TEST(s20_achievement_with_several_criteria_and_a_specific_target) {
    Fixture f;
    auto bran = f.add("Bran");
    auto& events = f.tw.world().events();
    const auto guid = bran.player->guid();
    events.publish(CreatureKilled{ObjectGuid::make(GuidType::creature, 1), 7, 1, guid, guid});
    events.publish(QuestCompleted{guid, 5});
    events.publish(ResourceGathered{guid, 1, 400, 2});
    TF_CHECK(!f.earned(*bran.player, 22));
    events.publish(ItemCrafted{guid, 101, 402, 1});  // a copper bar: also "Primer lingote" (target 402)
    TF_CHECK(f.earned(*bran.player, 22));
    TF_CHECK(f.earned(*bran.player, 24));
    events.publish(ItemCrafted{guid, 101, 403, 3});
    TF_CHECK_EQ(f.progression->statistic(*bran.player, StatisticId::STAT_ITEMS_CRAFTED), 4u);
    TF_CHECK_EQ(f.state(*bran.player).criteria[1001], 4u);
    TF_CHECK_EQ(f.progression->statistic(*bran.player, StatisticId::STAT_RESOURCES_GATHERED), 2u);
}

TF_TEST(s20_achievement_value_criteria_keep_the_highest_value) {
    Fixture f;
    auto cael = f.add("Cael");
    auto& events = f.tw.world().events();
    events.publish(LevelUp{cael.player->guid(), 9, 10});
    TF_CHECK(f.earned(*cael.player, 1));
    events.publish(ProfessionSkillUp{cael.player->guid(), 1, 149});
    events.publish(ReputationChanged{cael.player->guid(), 3, 9500});
    events.publish(ReputationChanged{cael.player->guid(), 3, 100});  // going down never undoes it
    TF_CHECK(!f.earned(*cael.player, 12));
    TF_CHECK(f.earned(*cael.player, 18));
    events.publish(ProfessionSkillUp{cael.player->guid(), 1, 150});
    TF_CHECK(f.earned(*cael.player, 12));
}

TF_TEST(s20_achievement_of_a_faction_does_not_count_for_the_other) {
    Fixture f;
    auto velo = f.add("Morgana", Faction::veil);
    TF_CHECK(f.progression->catalog().achievement(20)->faction == Faction::seal);
    f.progression->count(*velo.player, CriteriaType::battle_win, 0, 1, {7});
    TF_CHECK(!f.earned(*velo.player, 20));
    TF_CHECK(f.earned(*velo.player, 21));
    TF_CHECK(!f.state(*velo.player).criteria.contains(2001));
}

TF_TEST(s20_achievement_honorable_kills_and_deaths_feed_statistics) {
    Fixture f;
    auto dana = f.add("Dana");
    auto victim = f.add("Eber", Faction::veil);
    auto& events = f.tw.world().events();
    events.publish(HonorableKill{dana.player->guid(), victim.player->guid(), 30});
    events.publish(PlayerDied{victim.player->guid(), dana.player->guid()});
    TF_CHECK(f.earned(*dana.player, 16));
    TF_CHECK_EQ(f.progression->statistic(*dana.player, StatisticId::STAT_HONOR_EARNED), 30u);
    TF_CHECK_EQ(f.state(*dana.player).season_stats[1][static_cast<std::size_t>(StatisticId::STAT_HONOR_EARNED)], 30u);
    TF_CHECK_EQ(f.progression->statistic(*victim.player, StatisticId::STAT_DEATHS), 1u);
    // A creature killing a player is no kill credit for anybody.
    events.publish(CreatureKilled{ObjectGuid::make(GuidType::creature, 2), 9, 1, ObjectGuid::make(GuidType::creature, 3), {}});
    TF_CHECK_EQ(f.progression->statistic(*dana.player, StatisticId::STAT_CREATURES_KILLED), 0u);
}

// Spec test 2 and R7: an achievement added later is evaluated on entering.
TF_TEST(s20_backfill_grants_level_and_statistic_achievements_on_entering) {
    Fixture f;
    auto fion = f.add("Fion", Faction::seal, 0.0f, 1, 20);
    f.state(*fion.player).stats[static_cast<std::size_t>(StatisticId::STAT_QUESTS_COMPLETED)] = 12;
    f.enter(*fion.player);
    TF_CHECK(f.earned(*fion.player, 1));   // level 10
    TF_CHECK(!f.earned(*fion.player, 2));  // level 30
    TF_CHECK(f.earned(*fion.player, 8));   // 10 quests
    TF_CHECK_EQ(f.state(*fion.player).criteria[201], 20u);
    TF_CHECK_EQ(f.state(*fion.player).criteria[901], 12u);
    auto list = fion.client.expect(Opcode::SMSG_ALL_ACHIEVEMENTS);
    TF_CHECK(list.has_value());
    if (list) {
        auto b = reader(*list);
        TF_CHECK_EQ(b.read_u64().value_or(0), fion.player->guid().raw);
        TF_CHECK_EQ(b.read_u32().value_or(0), 20u);  // points
        TF_CHECK_EQ(b.read_u8().value_or(0), std::uint8_t{1});    // final
        TF_CHECK_EQ(b.read_u8().value_or(0), std::uint8_t{2});    // achievements 1 and 8
    }
    TF_CHECK(fion.client.expect(Opcode::SMSG_CRITERIA_UPDATE).has_value());
    TF_CHECK(fion.client.expect(Opcode::SMSG_KNOWN_TITLES).has_value());
    TF_CHECK(fion.client.expect(Opcode::SMSG_PRIVACY).has_value());
}

namespace {

void add_battle_result(Fixture& f, std::uint64_t battle, const Player& player, bool won, bool flipped, std::uint32_t honor) {
    auto& db = f.tw.characters_db();
    db.prepare(
          "INSERT INTO battle_participant_result (battle_id, character_guid, brecha_id, side, contested, won, fallen, eligible,"
          " level, xp_milli, honor, loot_table, loot_seed, consume_supplies) VALUES (?1, ?2, 1, ?3, 1, ?4, 0, 1, 10, 0, ?5, 0, 0, 0)")
        .bind(1, static_cast<std::int64_t>(battle))
        .bind(2, static_cast<std::int64_t>(player.guid().counter()))
        .bind(3, static_cast<int>(player.faction))
        .bind(4, won ? 1 : 0)
        .bind(5, honor)
        .run();
    db.prepare(
          "INSERT OR IGNORE INTO battle_result (battle_id, brecha_id, attackers, defenders, attack_raw, defense_raw, roll_attack,"
          " roll_defense, attack_final, defense_final, old_owner, new_owner, debuff_set_milli, debuff_cycles)"
          " VALUES (?1, 1, 1, 1, 0, 0, 0, 0, 0, 0, ?2, ?3, 0, 0)")
        .bind(1, static_cast<std::int64_t>(battle))
        .bind(2, flipped ? 2 : 1)
        .bind(3, 1)
        .run();
}

}  // namespace

// R9 and spec test "primeros del reino": everyone in the first winning battle, nobody later.
TF_TEST(s20_realm_first_goes_to_every_participant_of_the_same_battle) {
    Fixture f;
    auto a = f.add("Aine");
    auto b = f.add("Brigid");
    auto late = f.add("Conla");
    add_battle_result(f, 1, *a.player, true, true, 50);
    add_battle_result(f, 1, *b.player, true, true, 50);
    f.tw.world().events().publish(BreachBattleResolved{1});
    TF_CHECK(f.earned(*a.player, 20));
    TF_CHECK(f.earned(*b.player, 20));
    TF_CHECK(f.earned(*a.player, 13));
    TF_CHECK_EQ(f.progression->statistic(*a.player, StatisticId::STAT_BRECHAS_FLIPPED), 1u);
    TF_CHECK_EQ(f.progression->statistic(*a.player, StatisticId::STAT_HONOR_EARNED), 50u);

    add_battle_result(f, 2, *late.player, true, false, 10);
    f.tw.world().events().publish(BreachBattleResolved{2});
    TF_CHECK(f.earned(*late.player, 13));
    TF_CHECK(!f.earned(*late.player, 20));
    auto row = f.tw.characters_db().prepare("SELECT battle_id FROM realm_first WHERE achievement_id = 20");
    TF_CHECK(row.step());
    TF_CHECK_EQ(row.column_int(0), std::int64_t{1});
}

TF_TEST(s20_battle_credit_for_offline_participants_goes_to_their_statistics) {
    Fixture f;
    auto gone = f.add("Dian");
    const auto guid = gone.player->guid();
    add_battle_result(f, 3, *gone.player, true, false, 20);
    f.tw.world().remove_player(guid);
    f.tw.world().events().publish(BreachBattleResolved{3});
    auto stat = f.tw.characters_db().prepare("SELECT value FROM character_stat WHERE character_guid = ?1 AND stat = ?2");
    stat.bind(1, static_cast<std::int64_t>(guid.counter())).bind(2, static_cast<int>(StatisticId::STAT_BATTLES_WON));
    TF_CHECK(stat.step());
    TF_CHECK_EQ(stat.column_int(0), std::int64_t{1});
    auto season = f.tw.characters_db().prepare(
        "SELECT value FROM character_season_stat WHERE season_id = 1 AND character_guid = ?1 AND stat = ?2");
    season.bind(1, static_cast<std::int64_t>(guid.counter())).bind(2, static_cast<int>(StatisticId::STAT_HONOR_EARNED));
    TF_CHECK(season.step());
    TF_CHECK_EQ(season.column_int(0), std::int64_t{20});
}
