// grant_xp, levels, rest, sources, packets and persistence (S1-S8) through a
// TestWorld with s04_experience installed and fakes of zones and creatures.
#include "game/core/game_events.hpp"
#include "game/systems/s04_experience/tests/s04_fakes.hpp"
#include "tests/tf_test.hpp"

#include <vector>

using namespace tf;
using namespace tf::s04;
using namespace tf::s04::test;

namespace {

ByteBuffer read(const Packet& packet) { return ByteBuffer(std::span(packet.payload.data())); }

void kill(Fixture& f, std::uint32_t entry, std::uint8_t level, ObjectGuid tapped_by, ObjectGuid killer = {}) {
    const auto creature = ObjectGuid::make(GuidType::creature, 77);
    f.tw.world().events().publish(CreatureKilled{creature, entry, level, killer.empty() ? tapped_by : killer, tapped_by});
}

}  // namespace

TF_TEST(xp_creature_kill_gives_xp_to_the_tapper_with_racial_bonus) {
    Fixture f(human(1));
    std::vector<XpGained> gained;
    f.tw.world().events().subscribe<XpGained>([&](const XpGained& e) { gained.push_back(e); });
    kill(f, 1, 1, f.player->guid());
    TF_CHECK_EQ(f.xp->xp(*f.player), 52u);  // case 1: 50 x 1.05 = 52.5 -> 52
    TF_CHECK_EQ(gained.size(), 1u);
    if (!gained.empty()) {
        TF_CHECK_EQ(gained[0].amount, 52u);
        TF_CHECK(gained[0].source == XpSource::creature);
    }
}

TF_TEST(xp_kill_respects_tap_rights_rank_and_no_xp) {
    Fixture f(non_human(10));
    auto other_client = f.tw.connect();
    tf::test::PlayerSpec spec = non_human(10);
    spec.name = "Otro";
    Player& other = f.tw.spawn_player(other_client, spec);
    f.creatures->infos[5] = CreatureInfo{.entry = 5, .rank = 1};
    f.creatures->infos[6] = CreatureInfo{.entry = 6, .no_xp = true};

    // case 16: the killing blow is mine but the other player tapped it.
    kill(f, 1, 10, other.guid(), f.player->guid());
    TF_CHECK_EQ(f.xp->xp(*f.player), 0u);
    TF_CHECK_EQ(f.xp->xp(other), 95u);

    kill(f, 5, 10, f.player->guid());  // case 6: elite
    TF_CHECK_EQ(f.xp->xp(*f.player), 190u);
    kill(f, 6, 10, f.player->guid());  // R6
    TF_CHECK_EQ(f.xp->xp(*f.player), 190u);
    // No tapper recorded: the player with the killing blow.
    kill(f, 1, 10, ObjectGuid{}, f.player->guid());
    TF_CHECK_EQ(f.xp->xp(*f.player), 285u);
    // A gray creature gives nothing.
    kill(f, 1, 1, f.player->guid());
    TF_CHECK_EQ(f.xp->xp(*f.player), 285u);
}

TF_TEST(xp_rest_bonus_on_creatures_only) {
    Fixture f(non_human(1));
    f.state().rest_xp = 30;
    kill(f, 1, 1, f.player->guid());  // case 7
    TF_CHECK_EQ(f.xp->xp(*f.player), 80u);
    TF_CHECK_EQ(f.xp->rest_xp(*f.player), 0u);

    Fixture g(non_human(10));
    g.state().rest_xp = 500;
    TF_CHECK_EQ(g.xp->grant_xp(*g.player, 50, XpSource::creature), 100u);
    TF_CHECK_EQ(g.xp->rest_xp(*g.player), 450u);
    TF_CHECK_EQ(g.xp->grant_xp(*g.player, 50, XpSource::exploration), 50u);  // no rest outside creatures
    TF_CHECK_EQ(g.xp->rest_xp(*g.player), 450u);

    Fixture h(human(10));
    h.state().rest_xp = 500;
    TF_CHECK_EQ(h.xp->grant_xp(*h.player, 50, XpSource::creature), 102u);  // case 8: 52 + 50
}

TF_TEST(xp_level_up_crosses_several_levels_and_keeps_the_rest) {
    Fixture f(non_human(1));
    std::vector<LevelUp> ups;
    f.tw.world().events().subscribe<LevelUp>([&](const LevelUp& e) { ups.push_back(e); });
    TF_CHECK_EQ(f.xp->grant_xp(*f.player, 1500, XpSource::gm), 1500u);  // case 9
    TF_CHECK_EQ(f.player->level, 3u);
    TF_CHECK_EQ(f.xp->xp(*f.player), 200u);
    TF_CHECK_EQ(ups.size(), 1u);
    if (!ups.empty()) {
        TF_CHECK_EQ(ups[0].old_level, 1u);
        TF_CHECK_EQ(ups[0].new_level, 3u);
    }

    Fixture g(non_human(10));  // case 14: the reserve is kept in absolute XP
    g.state().rest_xp = 11400;
    g.xp->grant_xp(*g.player, 7600, XpSource::gm);
    TF_CHECK_EQ(g.player->level, 11u);
    TF_CHECK_EQ(g.xp->rest_xp(*g.player), 11400u);
}

TF_TEST(xp_level_cap_at_max_level) {
    Fixture f(non_human(59));
    f.xp->grant_xp(*f.player, 209800 + 5000, XpSource::gm);
    TF_CHECK_EQ(f.player->level, 60u);
    TF_CHECK_EQ(f.xp->xp(*f.player), 0u);
    TF_CHECK_EQ(f.xp->grant_xp(*f.player, 1000, XpSource::creature), 0u);  // case 10
    TF_CHECK_EQ(f.xp->xp(*f.player), 0u);
    TF_CHECK_EQ(f.player->level, 60u);
}

TF_TEST(xp_level_set_level_for_gm) {
    Fixture f(non_human(5));
    f.xp->grant_xp(*f.player, 100, XpSource::gm);
    f.xp->set_level(*f.player, 20);
    TF_CHECK_EQ(f.player->level, 20u);
    TF_CHECK_EQ(f.xp->xp(*f.player), 0u);
    f.xp->set_level(*f.player, 200);  // clamped
    TF_CHECK_EQ(f.player->level, 60u);
}

TF_TEST(xp_rest_offline_accrual_on_login) {
    Fixture f(non_human(10));  // case 13
    auto& state = f.state();
    state.rest_updated_at = f.impl().now_s() - 16 * 3600;
    state.resting = true;
    f.tw.world().events().publish(PlayerEnteredWorld{f.player->guid(), false});
    TF_CHECK_EQ(f.xp->rest_xp(*f.player), 760u);

    Fixture g(non_human(10));
    g.state().rest_updated_at = g.impl().now_s() - 16 * 3600;
    g.state().resting = false;
    g.tw.world().events().publish(PlayerEnteredWorld{g.player->guid(), false});
    TF_CHECK_EQ(g.xp->rest_xp(*g.player), 190u);

    Fixture h(non_human(10));
    h.state().rest_updated_at = h.impl().now_s() - 300 * 3600;
    h.state().resting = true;
    h.tw.world().events().publish(PlayerEnteredWorld{h.player->guid(), false});
    TF_CHECK_EQ(h.xp->rest_xp(*h.player), 11400u);  // cap 1.5 levels
}

TF_TEST(xp_rest_online_only_in_rest_areas) {
    Fixture f(non_human(10));
    f.tw.world().events().publish(PlayerEnteredWorld{f.player->guid(), true});
    TF_CHECK_EQ(f.xp->rest_xp(*f.player), 0u);
    f.client.take_received();

    f.tw.advance(std::chrono::seconds(10));  // outside: nothing
    TF_CHECK_EQ(f.xp->rest_xp(*f.player), 0u);

    f.zones->rest = true;  // walks into an inn
    f.tw.advance(std::chrono::milliseconds(1100));
    TF_CHECK(f.state().resting);
    auto state_packet = f.client.expect(Opcode::SMSG_XP_STATE);
    TF_CHECK(state_packet.has_value());
    if (state_packet) {
        auto b = read(*state_packet);
        b.read_u8();
        b.read_u8();
        b.read_u32();
        b.read_u32();
        b.read_u32();
        TF_CHECK_EQ(b.read_u8().value_or(9), 1u);  // REST_STATE_RESTING
    }
    // 8 hours online in the inn: 5 % of 7600 = 380.
    f.tw.advance(std::chrono::hours(8), std::chrono::seconds(30));
    const auto rest = f.xp->rest_xp(*f.player);
    TF_CHECK(rest >= 379u && rest <= 381u);
}

TF_TEST(xp_sources_exploration_once_per_region) {
    Fixture f(non_human(10));
    auto& events = f.tw.world().events();
    events.publish(RegionDiscovered{f.player->guid(), 42, 10});
    TF_CHECK_EQ(f.xp->xp(*f.player), 285u);
    events.publish(RegionDiscovered{f.player->guid(), 42, 10});  // case 11
    TF_CHECK_EQ(f.xp->xp(*f.player), 285u);
}

TF_TEST(xp_sources_gathering_and_crafting_by_color) {
    Fixture f(non_human(10));
    auto& events = f.tw.world().events();
    ResourceGathered unknown{f.player->guid(), 1, 2, 1};  // 13 did not say the colour: nothing
    events.publish(unknown);
    TF_CHECK_EQ(f.xp->xp(*f.player), 0u);
    ResourceGathered gray{f.player->guid(), 1, 2, 1, 10, 0};  // case 12
    events.publish(gray);
    TF_CHECK_EQ(f.xp->xp(*f.player), 0u);
    ResourceGathered orange{f.player->guid(), 1, 2, 1, 10, 3};
    events.publish(orange);
    TF_CHECK_EQ(f.xp->xp(*f.player), 38u);
    ItemCrafted yellow{f.player->guid(), 9, 3, 1, 10, 2};
    events.publish(yellow);
    TF_CHECK_EQ(f.xp->xp(*f.player), 80u);
}

TF_TEST(xp_sources_breach_battle_through_grant_xp) {
    Fixture f(human(12));  // case 15: 18 computes 0.08 x 10100 = 808
    TF_CHECK_EQ(f.xp->grant_xp(*f.player, 808, XpSource::breach_battle, 3), 848u);
    f.state().rest_xp = 1000;
    TF_CHECK_EQ(f.xp->grant_xp(*f.player, 808, XpSource::breach_battle, 3), 848u);  // no rest
}

TF_TEST(xp_packets_gain_levelup_visual_and_state) {
    Fixture f(human(1));
    f.tw.world().events().publish(PlayerEnteredWorld{f.player->guid(), true});
    auto state = f.client.expect(Opcode::SMSG_XP_STATE);
    TF_CHECK(state.has_value());
    if (state) {
        auto b = read(*state);
        TF_CHECK_EQ(b.read_u8().value_or(0), 1u);    // level
        TF_CHECK_EQ(b.read_u8().value_or(0), 60u);   // max level
        TF_CHECK_EQ(b.read_u32().value_or(9), 0u);   // xp
        TF_CHECK_EQ(b.read_u32().value_or(0), 400u); // xp_to_next
    }
    f.state().rest_xp = 10;
    kill(f, 1, 1, f.player->guid());
    auto gain = f.client.expect(Opcode::SMSG_XP_GAINED);
    TF_CHECK(gain.has_value());
    if (gain) {
        auto b = read(*gain);
        TF_CHECK_EQ(b.read_u32().value_or(0), 62u);  // 50 + 2 racial + 10 rest
        TF_CHECK_EQ(b.read_u8().value_or(9), static_cast<unsigned>(XpGainSource::XP_SOURCE_CREATURE));
        TF_CHECK_EQ(b.read_u64().value_or(0), ObjectGuid::make(GuidType::creature, 77).raw);
        TF_CHECK_EQ(b.read_u32().value_or(0), 10u);  // rest_bonus
        TF_CHECK_EQ(b.read_u32().value_or(0), 2u);   // racial_bonus
    }

    f.xp->grant_xp(*f.player, 400, XpSource::gm);
    auto info = f.client.expect(Opcode::SMSG_LEVELUP_INFO);
    TF_CHECK(info.has_value());
    if (info) TF_CHECK_EQ(read(*info).read_u8().value_or(0), 2u);
    auto visual = f.client.expect(Opcode::SMSG_LEVELUP_VISUAL);
    TF_CHECK(visual.has_value());
    if (visual) TF_CHECK_EQ(read(*visual).read_u64().value_or(0), f.player->guid().raw);
    TF_CHECK_EQ(f.client.count(Opcode::SMSG_XP_STATE), 1u);  // after the level-up
}

TF_TEST(xp_packets_levelup_info_carries_stat_gains_from_s03) {
    tf::test::PlayerSpec spec = human(1);
    Fixture f(spec, {"s03_stats", "s04_experience"});
    f.tw.world().events().publish(PlayerEnteredWorld{f.player->guid(), true});
    f.client.take_received();
    f.xp->grant_xp(*f.player, 400, XpSource::gm);
    auto info = f.client.expect(Opcode::SMSG_LEVELUP_INFO);
    TF_CHECK(info.has_value());
    if (!info) return;
    auto b = read(*info);
    TF_CHECK_EQ(b.read_u8().value_or(0), 2u);
    TF_CHECK(b.read_i32().value_or(0) > 0);  // more max health at level 2
}

TF_TEST(xp_persist_round_trip) {
    Fixture f(non_human(10));
    f.tw.world().events().publish(PlayerEnteredWorld{f.player->guid(), true});
    f.xp->grant_xp(*f.player, 1234, XpSource::gm);
    f.state().rest_xp = 777;
    f.state().resting = true;
    f.tw.world().events().publish(RegionDiscovered{f.player->guid(), 7, 1});
    const auto xp_before = f.xp->xp(*f.player);

    bool saved = false;
    f.tw.world().characters().save(*f.player, [&](bool ok) { saved = ok; });
    f.tw.tick();
    TF_CHECK(saved);

    Player copy(f.player->guid());
    copy.level = f.player->level;
    f.tw.world().characters().load(f.player->guid(), [&](bool ok, std::vector<CharacterPart::Apply> applies) {
        TF_CHECK(ok);
        for (auto& apply : applies) apply(copy);
    });
    f.tw.tick();
    const auto* loaded = copy.get<XpState>();
    TF_CHECK(loaded != nullptr);
    if (!loaded) return;
    TF_CHECK_EQ(loaded->xp, xp_before);
    TF_CHECK(loaded->rest_xp >= 777.0);
    TF_CHECK(loaded->resting);
    TF_CHECK(loaded->rest_updated_at != 0u);
    TF_CHECK(loaded->discovered_regions.count(7) == 1);

    f.tw.world().characters().erase(f.player->guid());
    f.tw.tick();
    auto rows = f.tw.characters_db().prepare("SELECT COUNT(*) FROM character_exploration");
    rows.step();
    TF_CHECK_EQ(rows.column_int(0), 0);
}
