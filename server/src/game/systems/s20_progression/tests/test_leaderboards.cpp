// Season leaderboards (R15-R21), season close (R19) and the CharacterPart.
#include "game/systems/s20_progression/tests/s20_fixture.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::s20;
using namespace tf::s20::test;

namespace {

void honor(Fixture& f, Player& player, std::uint32_t amount) {
    f.tw.world().events().publish(HonorableKill{player.guid(), ObjectGuid::make(GuidType::player, 9999), amount});
}

void make_account(Fixture& f, std::uint32_t id, int access_level) {
    f.tw.auth_db()
        .prepare("INSERT INTO account (id, username, password_hash, access_level, created_at) VALUES (?1, ?2, 'x', ?3, 0)")
        .bind(1, id)
        .bind(2, "cuenta" + std::to_string(id))
        .bind(3, access_level)
        .run();
}

struct Page {
    LeaderboardResult result = static_cast<LeaderboardResult>(0xFF);
    std::uint32_t season = 0;
    std::uint32_t own_rank = 0;
    std::uint32_t own_value = 0;
    std::vector<std::pair<std::string, std::uint32_t>> rows;  // name, value
};

Page query(Fixture& f, Character& c, LeaderboardBoard board, std::uint8_t faction = 0, std::uint8_t page = 0) {
    c.client.send(Opcode::CMSG_LEADERBOARD_QUERY, [&](ByteBuffer& b) {
        b.write_u8(static_cast<std::uint8_t>(board));
        b.write_u8(faction);
        b.write_u8(page);
    });
    f.tw.tick();
    f.tw.advance(std::chrono::milliseconds(3000));  // past the rate limit
    Page out;
    auto reply = c.client.expect(Opcode::SMSG_LEADERBOARD);
    if (!reply) return out;
    auto b = reader(*reply);
    out.result = static_cast<LeaderboardResult>(b.read_u8().value_or(0xFF));
    b.read_u8();
    b.read_u8();
    b.read_u8();
    out.season = b.read_u32().value_or(0);
    b.read_u64();
    out.own_rank = b.read_u32().value_or(0);
    out.own_value = b.read_u32().value_or(0);
    const auto count = b.read_u8().value_or(0);
    for (std::uint8_t i = 0; i < count; ++i) {
        b.read_u32();
        auto name = b.read_string().value_or("");
        b.read_u8();
        b.read_u8();
        b.read_u8();
        out.rows.emplace_back(name, b.read_u32().value_or(0));
    }
    return out;
}

}  // namespace

// Spec tests 4, 9 and 14: the hourly photo, hidden characters and GM accounts.
TF_TEST(s20_leaderboard_photo_ranks_honor_and_leaves_out_gms_and_hidden) {
    Fixture f;
    make_account(f, 1, 0);
    make_account(f, 2, 2);  // a GM
    auto aldara = f.add("Aldara", Faction::seal, 0.0f, 1);
    auto bran = f.add("Bran", Faction::veil, 0.0f, 1);
    auto gm = f.add("Maestro", Faction::seal, 0.0f, 2);
    auto shy = f.add("Timida", Faction::seal, 0.0f, 1);
    honor(f, *aldara.player, 100);
    honor(f, *bran.player, 300);
    honor(f, *gm.player, 9000);
    honor(f, *shy.player, 200);
    f.state(*shy.player).hide_ingame = true;

    // Before any batch with data the photo is empty: queries never compute.
    TF_CHECK(query(f, aldara, LeaderboardBoard::BOARD_SEASON_HONOR).rows.empty());

    for (Player* p : {aldara.player, bran.player, gm.player, shy.player}) f.save(*p);
    f.leaderboards->run_batch();
    auto general = query(f, aldara, LeaderboardBoard::BOARD_SEASON_HONOR);
    TF_CHECK(general.result == LeaderboardResult::LEADERBOARD_OK);
    TF_CHECK_EQ(general.season, 1u);
    TF_CHECK_EQ(general.rows.size(), 2u);
    if (general.rows.size() == 2) {
        TF_CHECK_EQ(general.rows[0].first, std::string("Bran"));
        TF_CHECK_EQ(general.rows[0].second, 300u);
        TF_CHECK_EQ(general.rows[1].first, std::string("Aldara"));
    }
    TF_CHECK_EQ(general.own_rank, 2u);
    TF_CHECK_EQ(general.own_value, 100u);

    // The hidden one sees their own rank (as if listed) but nobody sees them.
    auto hidden = query(f, shy, LeaderboardBoard::BOARD_SEASON_HONOR);
    TF_CHECK_EQ(hidden.own_rank, 2u);
    TF_CHECK_EQ(hidden.own_value, 200u);
    TF_CHECK_EQ(query(f, gm, LeaderboardBoard::BOARD_SEASON_HONOR).own_rank, 0u);

    auto seal = query(f, aldara, LeaderboardBoard::BOARD_SEASON_HONOR, 1);
    TF_CHECK_EQ(seal.rows.size(), 1u);
    TF_CHECK_EQ(seal.own_rank, 1u);

    auto snapshot = f.tw.characters_db().prepare("SELECT COUNT(*) FROM leaderboard_snapshot WHERE season_id = 1 AND board = 0 AND faction_side = 0");
    TF_CHECK(snapshot.step());
    TF_CHECK_EQ(snapshot.column_int(0), std::int64_t{3});  // Bran, Timida (hidden) and Aldara
}

TF_TEST(s20_leaderboard_query_validation_and_rate_limit) {
    Fixture f;
    auto aldara = f.add("Aldara");
    f.leaderboards->run_batch();
    TF_CHECK(query(f, aldara, static_cast<LeaderboardBoard>(9)).result == LeaderboardResult::LEADERBOARD_UNKNOWN_BOARD);
    TF_CHECK(query(f, aldara, LeaderboardBoard::BOARD_BATTLES_WON, 3).result == LeaderboardResult::LEADERBOARD_UNKNOWN_BOARD);
    TF_CHECK(query(f, aldara, LeaderboardBoard::BOARD_BATTLES_WON, 0, 10).result == LeaderboardResult::LEADERBOARD_BAD_PAGE);
    TF_CHECK(query(f, aldara, LeaderboardBoard::BOARD_BATTLES_WON, 0, 9).result == LeaderboardResult::LEADERBOARD_OK);

    for (int i = 0; i < 2; ++i) {
        aldara.client.send(Opcode::CMSG_LEADERBOARD_QUERY, [](ByteBuffer& b) {
            b.write_u8(0);
            b.write_u8(0);
            b.write_u8(0);
        });
    }
    f.tw.tick();
    auto first = aldara.client.expect(Opcode::SMSG_LEADERBOARD);
    auto second = aldara.client.expect(Opcode::SMSG_LEADERBOARD);
    TF_CHECK(first && second);
    if (second) TF_CHECK(static_cast<LeaderboardResult>(reader(*second).read_u8().value_or(0)) == LeaderboardResult::LEADERBOARD_RATE_LIMITED);
}

TF_TEST(s20_leaderboard_runs_by_itself_every_interval) {
    Fixture f;
    auto aldara = f.add("Aldara");
    f.tw.tick();  // the startup batch
    f.regions(*aldara.player, 4);
    f.save(*aldara.player);
    TF_CHECK(query(f, aldara, LeaderboardBoard::BOARD_REGIONS_DISCOVERED).rows.empty());
    f.tw.advance(std::chrono::milliseconds(3'600'000), std::chrono::milliseconds(60'000));
    auto page = query(f, aldara, LeaderboardBoard::BOARD_REGIONS_DISCOVERED);
    TF_CHECK_EQ(page.rows.size(), 1u);
    TF_CHECK_EQ(page.own_value, 4u);
}

// Spec tests 5 and 13: final standings and rewards, once even if closed twice.
TF_TEST(s20_season_close_saves_final_standings_and_rewards_once) {
    Fixture f;
    auto aldara = f.add("Aldara");
    auto offline = f.add("Ausente");
    honor(f, *aldara.player, 50);
    honor(f, *offline.player, 10);
    f.save(*aldara.player);
    f.save(*offline.player);
    const auto offline_guid = offline.player->guid().counter();
    f.tw.world().remove_player(offline.player->guid());

    f.now = parse_utc("2027-01-27T00:00:00Z").value_or(0);  // season 1 is over, season 2 runs
    f.leaderboards->run_batch();
    TF_CHECK(f.leaderboards->season_closed(1));
    TF_CHECK(f.progression->has_title(*aldara.player, 201));  // top 10 of honor
    TF_CHECK(f.progression->has_title(*aldara.player, 203));  // top 10 of achievement points
    TF_CHECK(!f.progression->has_title(*aldara.player, 202));
    TF_CHECK_EQ(aldara.client.count(Opcode::SMSG_TITLE_EARNED), 2u);
    TF_CHECK_EQ(f.leaderboards->photo_season(), 2u);

    auto final_rows = f.tw.characters_db().prepare("SELECT COUNT(*) FROM season_final WHERE season_id = 1 AND board = 0 AND faction_side = 0");
    TF_CHECK(final_rows.step());
    TF_CHECK_EQ(final_rows.column_int(0), std::int64_t{2});
    auto offline_title = f.tw.characters_db().prepare("SELECT COUNT(*) FROM character_title WHERE character_guid = ?1 AND title_id = 201");
    offline_title.bind(1, static_cast<std::int64_t>(offline_guid));
    TF_CHECK(offline_title.step());
    TF_CHECK_EQ(offline_title.column_int(0), std::int64_t{1});

    // Running the batch again never closes the season twice.
    aldara.client.take_received();
    f.leaderboards->run_batch();  // in memory season 1 is closed already: nothing runs
    auto deliveries = f.tw.characters_db().prepare("SELECT COUNT(*) FROM season_reward_delivery WHERE season_id = 1");
    TF_CHECK(deliveries.step());
    TF_CHECK_EQ(deliveries.column_int(0), std::int64_t{4});  // honor and points boards, two characters each
    TF_CHECK_EQ(aldara.client.count(Opcode::SMSG_TITLE_EARNED), 0u);
}

TF_TEST(s20_season_close_is_idempotent_across_restarts) {
    Fixture f;
    auto aldara = f.add("Aldara");
    honor(f, *aldara.player, 50);
    f.save(*aldara.player);
    // Simulates a delivery that was written by a previous run that crashed before season_state.
    f.tw.characters_db().exec("INSERT INTO season_reward_delivery (season_id, character_guid, reward_index, delivered_at) VALUES (1, 1, 0, 0)");
    f.now = parse_utc("2027-01-27T00:00:00Z").value_or(0);
    f.leaderboards->run_batch();
    TF_CHECK(f.leaderboards->season_closed(1));
    TF_CHECK(!f.progression->has_title(*aldara.player, 201));  // reward 0 already delivered: not again
    TF_CHECK(f.progression->has_title(*aldara.player, 203));
    TF_CHECK_EQ(aldara.client.count(Opcode::SMSG_TITLE_EARNED), 1u);
    auto deliveries = f.tw.characters_db().prepare("SELECT COUNT(*) FROM season_reward_delivery WHERE season_id = 1");
    TF_CHECK(deliveries.step());
    TF_CHECK_EQ(deliveries.column_int(0), std::int64_t{2});
}

TF_TEST(s20_persistence_round_trip_keeps_everything) {
    Fixture f;
    auto aldara = f.add("Aldara");
    f.regions(*aldara.player, 50);
    f.state(*aldara.player).active_title = 2;
    f.state(*aldara.player).show_in_chat = true;
    f.state(*aldara.player).hide_ingame = true;
    f.save(*aldara.player);
    f.save(*aldara.player);  // a second save must not fail on existing rows
    aldara.player->remove<ProgressionState>();

    bool loaded = false;
    f.tw.world().characters().load(aldara.player->guid(), [&](bool ok, std::vector<CharacterPart::Apply> applies) {
        loaded = ok;
        for (auto& apply : applies) apply(*aldara.player);
    });
    TF_CHECK(loaded);
    TF_CHECK(f.earned(*aldara.player, 6));
    TF_CHECK(f.earned(*aldara.player, 7));
    TF_CHECK_EQ(f.state(*aldara.player).achievements[7].earned_at, f.now);
    TF_CHECK_EQ(f.state(*aldara.player).criteria[701], 50u);
    TF_CHECK(f.progression->has_title(*aldara.player, 2));
    TF_CHECK_EQ(f.progression->active_title(*aldara.player), 2u);
    TF_CHECK(f.progression->show_title_in_chat(*aldara.player));
    TF_CHECK(f.state(*aldara.player).hide_ingame);
    TF_CHECK(f.state(*aldara.player).hide_public);
    TF_CHECK_EQ(f.progression->statistic(*aldara.player, StatisticId::STAT_REGIONS_DISCOVERED), 50u);
    TF_CHECK_EQ(f.state(*aldara.player).season_stats[1][static_cast<std::size_t>(StatisticId::STAT_ACHIEVEMENT_POINTS)], 35u);

    bool erased = false;
    f.tw.world().characters().erase(aldara.player->guid(), [&](bool ok) { erased = ok; });
    TF_CHECK(erased);
    auto rows = f.tw.characters_db().prepare("SELECT COUNT(*) FROM character_achievement");
    TF_CHECK(rows.step());
    TF_CHECK_EQ(rows.column_int(0), std::int64_t{0});
}
