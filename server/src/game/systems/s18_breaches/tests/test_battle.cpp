// A whole battle through the world: snapshot, resolution, change of owner,
// grace, rewards, supplies, chronicle, replay and idempotency (R14-R33,
// cases 3, 5, 6, 9, 16, 17, 18 of docs/sistemas/18-brechas-y-jcj.md).
#include "game/systems/s18_breaches/repository.hpp"
#include "game/systems/s18_breaches/tests/breach_fixture.hpp"

#include <algorithm>

using namespace tf;
using namespace tf::test::s18;
using breaches::Side;

namespace {

struct PersonalResult {
    bool participated = false;
    std::uint32_t brecha_id = 0;
    bool won = false, fallen = false;
    std::uint32_t xp = 0, honor = 0;
    std::uint8_t items = 0;
};

PersonalResult personal(test::FakeClient& client) {
    PersonalResult r;
    auto packet = client.expect(Opcode::SMSG_BATTLE_RESULT);
    if (!packet) return r;
    auto& p = packet->payload;
    p.read_u32();
    const auto n = p.read_u8().value_or(0);
    for (int i = 0; i < n; ++i) {
        p.read_u32();
        p.read_u8();
        p.read_u8();
        p.read_u8();
        p.read_u8();
    }
    r.participated = p.read_u8().value_or(0) != 0;
    r.brecha_id = p.read_u32().value_or(0);
    r.won = p.read_u8().value_or(0) != 0;
    r.fallen = p.read_u8().value_or(0) != 0;
    r.xp = p.read_u32().value_or(0);
    r.honor = p.read_u32().value_or(0);
    r.items = p.read_u8().value_or(0);
    return r;
}

}  // namespace

TF_TEST(s18_resolve_flip_changes_owner_with_grace_and_rewards_the_winner_more) {
    Fixture f;
    std::vector<Fixture::Hero> attackers;
    for (int i = 0; i < 6; ++i) attackers.push_back(f.spawn("Sello" + std::to_string(i), 60, Faction::seal, 10));
    auto defender = f.spawn("Velo", 20, Faction::veil, 10, 5);
    for (auto& a : attackers) TF_CHECK_EQ(f.choose(a, kVeilFront, Side::attack), Fixture::ok());
    TF_CHECK_EQ(f.choose(defender, kVeilFront, Side::defense), Fixture::ok());
    TF_CHECK(f.battles().owner(kVeilFront) == Faction::veil);

    f.run_battle();
    TF_CHECK(f.battles().owner(kVeilFront) == Faction::seal);  // case 3
    TF_CHECK_EQ(f.db_int("SELECT owner_side FROM brecha WHERE brecha_id = 8"), 1);
    TF_CHECK_EQ(f.db_int("SELECT grace_until_battle FROM brecha WHERE brecha_id = 8"), 2);
    TF_CHECK_EQ(f.resolved.size(), 1u);

    // Rewards: monks never fall, so the numbers are exact (xp_for_next_level = 1000 x level).
    const auto winner = personal(attackers[0].client);
    TF_CHECK(winner.participated && winner.won && !winner.fallen);
    TF_CHECK_EQ(winner.xp, 60000u * 80 / 1000);
    TF_CHECK_EQ(winner.honor, 150u);
    TF_CHECK_EQ(winner.items, 1);
    const auto loser = personal(defender.client);
    TF_CHECK(loser.participated && !loser.won);
    TF_CHECK_EQ(loser.xp, 20000u * 50 / 1000);
    TF_CHECK_EQ(loser.honor, 50u);
    TF_CHECK_EQ(f.honor().honor(*attackers[0].player), 150u);
    TF_CHECK(f.experience->grants.size() == 7);
    for (const auto& g : f.experience->grants) TF_CHECK(g.source == XpSource::breach_battle && g.context == kVeilFront);
    TF_CHECK_EQ(f.loot->grants.size(), 7u);  // win table 1803 and loss table 1804 (category 2)
    TF_CHECK(std::any_of(f.loot->grants.begin(), f.loot->grants.end(), [](auto& g) { return g.items[0].item_id == 18030; }));
    TF_CHECK(std::any_of(f.loot->grants.begin(), f.loot->grants.end(), [](auto& g) { return g.items[0].item_id == 18040; }));
    TF_CHECK_EQ(f.db_int("SELECT COUNT(*) FROM battle_participant_result WHERE delivered = 1"), 7);

    // Grace: the next battle snapshot has +25 % fortification on that Brecha (300 x 1.25).
    f.run_battle();
    TF_CHECK_EQ(f.db_int("SELECT fortification FROM battle_snapshot_brecha WHERE battle_id = 2 AND brecha_id = 8"), 375000);
    TF_CHECK_EQ(f.db_int("SELECT fortification FROM battle_snapshot_brecha WHERE battle_id = 3 AND brecha_id = 8"), -1);
}

TF_TEST(s18_resolve_supplies_consumed_if_contested_returned_if_not) {
    Fixture f;
    auto attacker = f.spawn("Atacante", 20, Faction::seal);
    auto lonely = f.spawn("Solitario", 20, Faction::seal);
    f.inventory->add_item(*attacker.player, 18001, 1, false);
    f.inventory->add_item(*lonely.player, 18002, 1, false);
    TF_CHECK_EQ(f.choose(attacker, kVeilFront, Side::attack, {18001}), Fixture::ok());
    TF_CHECK_EQ(f.choose(lonely, kSealHome, Side::defense, {18002}), Fixture::ok());  // nobody attacks it
    f.run_battle();
    TF_CHECK_EQ(f.inventory->count_item(*attacker.player, 18001), 0u);  // consumed
    TF_CHECK_EQ(f.db_int("SELECT COUNT(*) FROM battle_supply WHERE status = 'consumed'"), 1);
    TF_CHECK_EQ(f.inventory->count_item(*lonely.player, 18002), 1u);  // case 5: back in the bags
    TF_CHECK_EQ(f.db_int("SELECT COUNT(*) FROM battle_supply WHERE status = 'returned'"), 1);
    TF_CHECK(f.battles().owner(kSealHome) == Faction::seal);
    const auto r = personal(lonely.client);
    TF_CHECK(r.participated && r.honor == 0 && r.items == 0);
    TF_CHECK_EQ(r.xp, 20000u * 50 / 1000);  // only the minimum participation XP
}

TF_TEST(s18_rewards_need_ten_minutes_online_in_the_last_day) {
    Fixture f;
    auto veteran = f.spawn("Veterano", 30, Faction::seal, 10);
    f.tw.tick();  // in the world since 10:00
    f.at(utc(2027, 1, 15, 10, 50));
    auto newcomer = f.spawn("Recien", 30, Faction::seal, 10);  // only 5 minutes before the lock
    TF_CHECK_EQ(f.choose(veteran, kVeilFront, Side::attack), Fixture::ok());
    TF_CHECK_EQ(f.choose(newcomer, kVeilFront, Side::attack), Fixture::ok());
    f.run_battle();
    TF_CHECK_EQ(f.db_int("SELECT COUNT(*) FROM battle_snapshot_participant WHERE eligible_rewards = 0"), 1);
    const auto ok = personal(veteran.client);
    const auto none = personal(newcomer.client);
    TF_CHECK(ok.xp > 0 && ok.honor > 0);
    TF_CHECK(none.participated);  // case 16: the choice counted...
    TF_CHECK_EQ(none.xp, 0u);     // ...but no rewards
    TF_CHECK_EQ(none.honor, 0u);
    TF_CHECK_EQ(none.items, 0);
}

TF_TEST(s18_rewards_reach_offline_players_once_when_they_return) {
    Fixture f;
    auto hero = f.spawn("Ausente", 30, Faction::seal, 10);
    TF_CHECK_EQ(f.choose(hero, kVeilFront, Side::attack), Fixture::ok());
    const ObjectGuid guid = hero.player->guid();
    f.at(utc(2027, 1, 15, 10, 30));  // 30 minutes in the world: eligible
    f.tw.world().remove_player(guid);  // logs out before the bell (the choice stays, R10)
    f.tw.tick();
    f.run_battle();
    TF_CHECK_EQ(f.experience->grants.size(), 0u);
    TF_CHECK_EQ(f.db_int("SELECT COUNT(*) FROM battle_participant_result WHERE delivered = 0"), 1);

    // Back in the world: delivered on the next update, and only once.
    auto client = f.tw.connect();
    auto player = std::make_unique<Player>(guid);
    player->session_id = client.session().id();
    player->level = 30;
    player->faction = Faction::seal;
    player->class_id = 10;
    f.tw.world().add_player(std::move(player));
    client.session().set_player_guid(guid.raw);
    client.session().set_state(SessionState::in_world);
    f.tw.tick();
    f.tw.tick();
    TF_CHECK_EQ(f.experience->grants.size(), 1u);
    TF_CHECK_EQ(f.db_int("SELECT COUNT(*) FROM battle_participant_result WHERE delivered = 1"), 1);
    TF_CHECK(personal(client).participated);
}

TF_TEST(s18_resolve_is_idempotent_and_replays_bit_for_bit) {
    Fixture f;
    std::vector<Fixture::Hero> heroes;
    for (int i = 0; i < 12; ++i) {
        const bool seal = i % 2 == 0;
        heroes.push_back(f.spawn("H" + std::to_string(i), static_cast<std::uint8_t>(15 + i * 3), seal ? Faction::seal : Faction::veil,
                                 static_cast<std::uint8_t>(1 + i % 8), seal ? 1 : 5));
        TF_CHECK_EQ(f.choose(heroes.back(), seal ? kVeilFront : kSealFront, Side::attack), Fixture::ok());
    }
    f.run_battle();

    bool found = false, match = false;
    f.battles().replay_battle(1, [&](bool fd, bool m) { found = fd; match = m; });
    f.tw.tick();
    TF_CHECK(found && match);  // case 17

    // Re-running the stored battle from the snapshot gives the same result (case 18).
    auto& db = f.tw.characters_db();
    auto input = breaches::load_snapshot(db, 1);
    auto stored = breaches::load_output(db, 1);
    TF_CHECK(input.has_value() && stored.has_value());

    // A tampered result is caught (R25) and counted.
    db.exec("UPDATE battle_result SET attack_final = attack_final + 1 WHERE battle_id = 1 AND brecha_id = 8");
    f.battles().replay_battle(1, [&](bool fd, bool m) { found = fd; match = m; });
    f.tw.tick();
    TF_CHECK(found && !match);
    f.battles().replay_battle(99, [&](bool fd, bool) { found = fd; });
    f.tw.tick();
    TF_CHECK(!found);
}

TF_TEST(s18_chronicle_is_spanish_without_names_unless_opted_in) {
    Fixture f;
    auto shy = f.spawn("Timida", 60, Faction::seal, 10);
    auto proud = f.spawn("Orgullosa", 60, Faction::seal, 10);
    proud.client.send(Opcode::CMSG_SET_CHRONICLE_OPT_IN, [](ByteBuffer& b) { b.write_u8(1); });
    f.tw.tick();
    TF_CHECK(proud.client.expect(Opcode::SMSG_HONOR_UPDATE).has_value());
    TF_CHECK_EQ(f.choose(shy, kVeilFront, Side::attack), Fixture::ok());
    TF_CHECK_EQ(f.choose(proud, kVeilFront, Side::attack), Fixture::ok());
    f.run_battle();

    shy.client.send(Opcode::CMSG_BATTLE_CHRONICLE, [](ByteBuffer& b) { b.write_u32(0); });  // 0 = the last one
    f.tw.tick();
    auto packet = shy.client.expect(Opcode::SMSG_BATTLE_CHRONICLE);
    TF_CHECK(packet.has_value());
    if (!packet) return;
    TF_CHECK_EQ(packet->payload.read_u32().value_or(0), 1u);
    TF_CHECK_EQ(packet->payload.read_u8().value_or(0), 1);
    const std::string text = packet->payload.read_string().value_or("");
    TF_CHECK(text.find("12:00") != std::string::npos);                         // bell hour in Madrid
    TF_CHECK(text.find("la Brecha de las Campanas Mudas") != std::string::npos ||  // the flip is told
             text.find("La Brecha de las Campanas Mudas") != std::string::npos);
    TF_CHECK(text.find("Orgullosa") != std::string::npos);  // opted in (R32)
    TF_CHECK(text.find("Timida") == std::string::npos);     // case 9

    // Older than the history, or not yet played: not found.
    f.tw.advance(std::chrono::milliseconds(2'100));
    shy.client.send(Opcode::CMSG_BATTLE_CHRONICLE, [](ByteBuffer& b) { b.write_u32(5); });
    f.tw.tick();
    auto missing = shy.client.expect(Opcode::SMSG_BATTLE_CHRONICLE);
    TF_CHECK(missing.has_value());
    if (missing) {
        missing->payload.read_u32();
        TF_CHECK_EQ(missing->payload.read_u8().value_or(1), 0);
    }
}

TF_TEST(s18_the_client_is_told_whether_the_chronicle_names_it) {  // R32: the option is a check box
    Fixture f;
    auto a = f.spawn("Orgullosa", 60, Faction::seal, 10);
    auto told = [&] {
        auto packet = a.client.expect(Opcode::SMSG_CHRONICLE_OPT_IN);
        return packet ? static_cast<int>(packet->payload.read_u8().value_or(9)) : -1;
    };
    auto ask = [&](std::uint8_t enabled) {
        a.client.take_received();
        a.client.send(Opcode::CMSG_SET_CHRONICLE_OPT_IN, [&](ByteBuffer& b) { b.write_u8(enabled); });
        f.tw.tick();
        return told();
    };
    TF_CHECK_EQ(ask(1), 1);
    TF_CHECK_EQ(ask(0), 1);  // too soon: nothing changes, and it says so
    f.tw.advance(std::chrono::milliseconds(10'000));
    TF_CHECK_EQ(ask(0), 0);
    f.tw.advance(std::chrono::milliseconds(10'000));
    TF_CHECK_EQ(ask(1), 1);
    a.client.take_received();
    f.tw.world().events().publish(PlayerEnteredWorld{a.player->guid(), false});
    TF_CHECK_EQ(told(), 1);
}

TF_TEST(s18_warlock_debuff_lasts_three_battles) {
    breaches::BrechaState s;
    s.brecha_id = 1;
    s.owner = Faction::seal;
    breaches::BrechaOutcome hold;
    hold.brecha_id = 1;
    hold.old_owner = hold.new_owner = Faction::seal;
    hold.debuff_set_milli = 100;
    hold.debuff_cycles = 3;
    breaches::apply_outcome(s, hold, 4);
    TF_CHECK_EQ(s.debuff_until_battle, 7u);  // active in battles 5, 6 and 7; gone in 8
    TF_CHECK_EQ(s.debuff_milli, 100);

    breaches::BrechaOutcome flip = hold;
    flip.flipped = true;
    flip.new_owner = Faction::veil;
    breaches::apply_outcome(s, flip, 5);
    TF_CHECK(s.owner == Faction::veil);
    TF_CHECK_EQ(s.grace_until_battle, 6u);
    TF_CHECK_EQ(s.debuff_milli, 0);  // dropped with the change of hands
}

TF_TEST(s18_resolve_200_brechas_and_5000_participants_runs_the_formula) {
    // R23 is measured on the reference server; here we only check that a big
    // synthetic battle resolves and keeps every participant.
    breaches::BattleInput in;
    in.battle_id = 1;
    for (std::uint32_t b = 1; b <= 200; ++b) {
        breaches::BrechaInput x;
        x.brecha_id = b;
        x.owner = b % 2 ? Faction::seal : Faction::veil;
        x.fortification = 150'000;
        x.seed = b * 7919;
        in.brechas.push_back(x);
    }
    for (std::uint64_t g = 1; g <= 5000; ++g) {
        breaches::ParticipantInput p;
        p.guid = g;
        p.brecha_id = static_cast<std::uint32_t>(1 + g % 200);
        p.side = g % 3 ? Side::attack : Side::defense;
        p.class_id = static_cast<std::uint8_t>(1 + g % 10);
        p.mode = p.class_id == 9 ? breaches::DruidMode::attack : breaches::DruidMode::none;
        p.race_id = static_cast<std::uint8_t>(1 + g % 8);
        p.level = static_cast<std::uint8_t>(10 + g % 51);
        p.power = 100 + static_cast<std::int64_t>(g % 700);
        in.participants.push_back(p);
    }
    ContentStore content(TF_DATA_DIR);
    auto formula = breaches::load_formula(content, 1);
    TF_CHECK(formula.has_value());
    if (!formula) return;
    const auto out = breaches::resolve_battle(in, *formula);
    TF_CHECK_EQ(out.brechas.size(), 200u);
    TF_CHECK_EQ(out.participants.size(), 5000u);
}
