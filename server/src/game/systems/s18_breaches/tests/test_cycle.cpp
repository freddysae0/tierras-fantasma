// The battle cycle: open -> locked -> resolving -> published (R1-R4, R14,
// cases 2, 14 and 26 of docs/sistemas/18-brechas-y-jcj.md).
#include "game/systems/s18_breaches/tests/breach_fixture.hpp"

using namespace tf;
using namespace tf::test::s18;
using breaches::CycleStatus;
using breaches::Side;

TF_TEST(s18_cycle_opens_locks_resolves_and_publishes) {
    Fixture f;  // 2027-01-15 10:00 UTC = 11:00 Madrid
    auto& b = f.battles();
    TF_CHECK(b.status() == CycleStatus::open);
    TF_CHECK_EQ(b.current_battle_id(), 1u);
    TF_CHECK_EQ(b.bell_at(), utc(2027, 1, 15, 11));  // 12:00 Madrid
    TF_CHECK_EQ(f.db_int("SELECT COUNT(*) FROM battle_cycle WHERE battle_id = 1 AND status = 'open'"), 1);

    f.at(utc(2027, 1, 15, 10, 54));
    TF_CHECK(b.status() == CycleStatus::open);
    f.at(utc(2027, 1, 15, 10, 55));  // 5 minutes before: locked, snapshot in the DB
    TF_CHECK(b.status() == CycleStatus::locked);
    TF_CHECK_EQ(f.db_int("SELECT COUNT(*) FROM battle_cycle WHERE battle_id = 1 AND status = 'locked'"), 1);
    TF_CHECK_EQ(f.db_int("SELECT COUNT(*) FROM battle_snapshot_brecha WHERE battle_id = 1"), 8);

    f.at(utc(2027, 1, 15, 11));  // the bell: resolved, published, next cycle open
    TF_CHECK_EQ(f.db_int("SELECT COUNT(*) FROM battle_cycle WHERE battle_id = 1 AND status = 'published'"), 1);
    TF_CHECK_EQ(f.db_int("SELECT COUNT(*) FROM battle_result WHERE battle_id = 1"), 8);
    TF_CHECK_EQ(f.db_int("SELECT COUNT(*) FROM battle_chronicle WHERE battle_id = 1"), 1);
    TF_CHECK_EQ(f.resolved.size(), 1u);
    if (!f.resolved.empty()) TF_CHECK_EQ(f.resolved[0], 1u);
    TF_CHECK(b.status() == CycleStatus::open);
    TF_CHECK_EQ(b.current_battle_id(), 2u);
    TF_CHECK_EQ(b.bell_at(), utc(2027, 1, 15, 17));
    TF_CHECK_EQ(b.last_published_battle(), 1u);
}

TF_TEST(s18_cycle_bell_warnings_at_30_15_and_5_minutes) {
    Fixture f;
    auto hero = f.spawn("Aldara");
    f.at(utc(2027, 1, 15, 10, 29));
    TF_CHECK_EQ(hero.client.count(Opcode::SMSG_BATTLE_BELL_WARNING), 0u);
    f.at(utc(2027, 1, 15, 10, 30));
    f.at(utc(2027, 1, 15, 10, 31));  // not twice
    TF_CHECK_EQ(hero.client.count(Opcode::SMSG_BATTLE_BELL_WARNING), 1u);
    f.at(utc(2027, 1, 15, 10, 45));
    f.at(utc(2027, 1, 15, 10, 55));
    auto all = hero.client.take_received();
    std::vector<std::uint8_t> minutes;
    for (auto& p : all) {
        if (p.opcode == Opcode::SMSG_BATTLE_BELL_WARNING) minutes.push_back(p.payload.read_u8().value_or(0));
    }
    TF_CHECK_EQ(minutes.size(), 3u);
    if (minutes.size() == 3) {
        TF_CHECK_EQ(minutes[0], 30);
        TF_CHECK_EQ(minutes[1], 15);
        TF_CHECK_EQ(minutes[2], 5);
    }
    TF_CHECK_EQ(f.chat->broadcasts.size(), 3u);
    if (!f.chat->broadcasts.empty()) TF_CHECK_EQ(f.chat->broadcasts[0], std::string("Faltan 30 minutos para la campana de las Brechas."));
}

TF_TEST(s18_cycle_choice_after_the_lock_is_rejected_never_half_done) {
    Fixture f;
    auto early = f.spawn("Temprano");
    auto late = f.spawn("Tardio");

    // A choice processed in the same tick as the lock (packets run before the
    // systems): it is fully in, snapshot included.
    early.client.send(Opcode::CMSG_BATTLE_CHOOSE, [](ByteBuffer& b) {
        b.write_u32(kSealHome);
        b.write_u8(1);
        b.write_u8(0);
        b.write_u8(0);
    });
    f.at(utc(2027, 1, 15, 10, 55));
    TF_CHECK_EQ(f.last_choice_result(early), Fixture::ok());
    TF_CHECK_EQ(f.db_int("SELECT COUNT(*) FROM battle_snapshot_participant WHERE battle_id = 1"), 1);

    // Any later choice gets `locked` and changes nothing.
    TF_CHECK_EQ(f.choose(late, kSealHome, Side::defense), Fixture::code(BattleChoiceResult::BATTLE_CHOICE_LOCKED));
    TF_CHECK_EQ(f.cancel(early), Fixture::code(BattleChoiceResult::BATTLE_CHOICE_LOCKED));
    TF_CHECK(f.battles().choice_of(late.player->guid()) == nullptr);
    TF_CHECK(f.battles().choice_of(early.player->guid()) != nullptr);
    TF_CHECK_EQ(f.db_int("SELECT COUNT(*) FROM battle_snapshot_participant WHERE battle_id = 1"), 1);
}

TF_TEST(s18_cycle_bell_on_the_spring_summer_time_day) {
    // Sunday 28 March 2027, 00:30 UTC = 01:30 Madrid (still winter time).
    Fixture f(utc(2027, 3, 28, 0, 30));
    TF_CHECK_EQ(f.battles().bell_at(), utc(2027, 3, 28, 4));  // 06:00 Madrid in summer time
    f.run_battle();
    TF_CHECK_EQ(f.battles().bell_at(), utc(2027, 3, 28, 10));  // 12:00 Madrid
}

TF_TEST(s18_cycle_bell_on_the_autumn_summer_time_day) {
    // Sunday 31 October 2027, 00:30 UTC = 02:30 Madrid (summer time, the clock goes back at 03:00).
    Fixture f(utc(2027, 10, 31, 0, 30));
    TF_CHECK_EQ(f.battles().bell_at(), utc(2027, 10, 31, 5));  // 06:00 Madrid in winter time
}

TF_TEST(s18_cycle_state_query_reports_bell_in_utc_and_front) {
    Fixture f;
    auto hero = f.spawn("Aldara");
    hero.client.send(Opcode::CMSG_BATTLE_STATE_QUERY);
    hero.client.send(Opcode::CMSG_BATTLE_STATE_QUERY);  // rate limited: one answer
    f.tw.tick();
    TF_CHECK_EQ(hero.client.count(Opcode::SMSG_BATTLE_STATE), 1u);
    auto state = hero.client.expect(Opcode::SMSG_BATTLE_STATE);
    TF_CHECK(state.has_value());
    if (!state) return;
    auto& p = state->payload;
    TF_CHECK_EQ(p.read_u32().value_or(0), 1u);
    TF_CHECK_EQ(p.read_u8().value_or(9), 0);  // open
    TF_CHECK_EQ(p.read_u64().value_or(0), static_cast<std::uint64_t>(utc(2027, 1, 15, 11)));
    TF_CHECK_EQ(p.read_u32().value_or(0), 3600u);
    const auto count = p.read_u8().value_or(0);
    std::set<std::uint32_t> ids;
    for (int i = 0; i < count; ++i) {
        ids.insert(p.read_u32().value_or(0));
        p.read_u32();
        p.read_u8();
        p.read_u16();
        p.read_u8();
        p.read_u8();
        p.read_u8();
        p.read_u8();
    }
    // Seal sees its own four Brechas and the enemy front (4, 5, 8), never 6.
    TF_CHECK(ids.contains(kSealHome) && ids.contains(kSealFront) && ids.contains(kVeilFront));
    TF_CHECK(!ids.contains(kVeilBehind));
}
