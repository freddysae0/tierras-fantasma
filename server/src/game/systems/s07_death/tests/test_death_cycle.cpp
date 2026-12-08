// Death, release, reclaim and spirit healer (07: R1-R10, R16; test cases 1-9, 12, 19).
#include "game/core/game_events.hpp"
#include "game/systems/s07_death/tests/s07_fakes.hpp"
#include "tests/tf_test.hpp"

#include <chrono>

using namespace tf;
using namespace tf::test::s07;
using namespace std::chrono_literals;

namespace {

ObjectGuid a_creature() { return ObjectGuid::make(GuidType::creature, 999); }

}  // namespace

TF_TEST(death_kill_by_creature_makes_a_corpse_and_notifies) {
    Fixture f;
    auto client = f.tw.connect();
    auto watcher_client = f.tw.connect();
    auto& player = f.spawn(client, "Aldara", Faction::seal, 5, 5);
    f.spawn(watcher_client, "Bran", Faction::seal, 8, 5);
    std::vector<PlayerDied> died;
    f.tw.world().events().subscribe<PlayerDied>([&](const PlayerDied& e) { died.push_back(e); });

    f.death().kill_player(player, a_creature());

    TF_CHECK(f.death().death_state(player) == IDeath::State::corpse);
    TF_CHECK(f.death().is_dead(player));
    TF_CHECK(!f.death().is_ghost(player));
    TF_CHECK_EQ(f.combat->stopped, 1);
    TF_CHECK_EQ(f.spells->auras_removed_on_death, 1);
    TF_CHECK_EQ(f.items->death_losses.size(), 1u);
    TF_CHECK_EQ(died.size(), 1u);
    auto packet = client.expect(Opcode::SMSG_PLAYER_DIED);
    TF_CHECK(packet.has_value());
    if (packet) {
        ByteBuffer b(std::span(packet->payload.data()));
        TF_CHECK_EQ(b.read_u64().value_or(0), a_creature().raw);
        TF_CHECK_EQ(b.read_u8().value_or(9), static_cast<std::uint8_t>(KillerType::KILLER_CREATURE));
        TF_CHECK_EQ(b.read_u8().value_or(0), 10);  // durability_lost_pct
        TF_CHECK_EQ(b.read_u32().value_or(0), 360000u);
    }
    TF_CHECK_EQ(watcher_client.count(Opcode::SMSG_UNIT_DIED), 1u);

    f.death().kill_player(player, a_creature());  // already dead: nothing new
    TF_CHECK_EQ(died.size(), 1u);
}

TF_TEST(death_durability_pvp_death_reports_zero) {
    Fixture f;
    auto client = f.tw.connect();
    auto killer_client = f.tw.connect();
    auto& player = f.spawn(client, "Aldara");
    auto& killer = f.spawn(killer_client, "Brujo", Faction::veil);
    f.death().kill_player(player, killer.guid());
    TF_CHECK_EQ(f.items->death_losses.size(), 1u);  // 09 decides: nothing when the killer is a player
    if (!f.items->death_losses.empty()) TF_CHECK(f.items->death_losses[0] == killer.guid());
    auto packet = client.expect(Opcode::SMSG_PLAYER_DIED);
    TF_CHECK(packet.has_value());
    if (packet) {
        ByteBuffer b(std::span(packet->payload.data()));
        b.read_u64();
        TF_CHECK_EQ(b.read_u8().value_or(9), static_cast<std::uint8_t>(KillerType::KILLER_PLAYER));
        TF_CHECK_EQ(b.read_u8().value_or(9), 0);
    }
}

TF_TEST(death_release_only_as_corpse_to_own_or_neutral_graveyard) {
    Fixture f;
    auto client = f.tw.connect();
    auto& player = f.spawn(client, "Aldara", Faction::seal, 15, 0);  // Velo graveyard (20,0) is closest: never enemy

    client.send(Opcode::CMSG_REPOP_REQUEST);
    f.tw.tick();
    TF_CHECK(failure(client) == err(DeathActionError::DEATH_ERR_NOT_CORPSE));

    f.death().kill_player(player, a_creature());
    f.tw.advance(1100ms);  // past the repop rate limit
    client.send(Opcode::CMSG_REPOP_REQUEST);
    f.tw.tick();
    TF_CHECK(f.death().is_ghost(player));
    TF_CHECK_EQ(player.position.x, 0.0f);  // neutral (0, 40): 42.7 tiles, closer than the Sello one (65)
    TF_CHECK_EQ(player.position.y, 40.0f);
    TF_CHECK(client.expect(Opcode::SMSG_DEATH_RELEASE_LOC).has_value());
    auto corpse = client.expect(Opcode::SMSG_CORPSE_LOCATION);
    TF_CHECK(corpse.has_value());
    if (corpse) {
        ByteBuffer b(std::span(corpse->payload.data()));
        b.read_u32();
        TF_CHECK_EQ(b.read_f32().value_or(0), 15.0f);
    }
    TF_CHECK_EQ(f.death().movement_speed_multiplier(player), 1.25f);
}

TF_TEST(death_release_prefers_generated_graveyard_and_veil_goes_to_its_own) {
    Fixture f;
    auto client = f.tw.connect();
    auto other = f.tw.connect();
    auto& veil = f.spawn(client, "Velada", Faction::veil, 15, 0);
    f.death().kill_player(veil, a_creature());
    client.send(Opcode::CMSG_REPOP_REQUEST);
    f.tw.tick();
    TF_CHECK_EQ(veil.position.x, 20.0f);  // its own graveyard from the data file

    f.terrain->graveyard = PointOfInterest{7, PoiKind::graveyard, 0, 3.0f, 3.0f, 1, Faction::none, 0};
    auto& seal = f.spawn(other, "Sellada", Faction::seal, 15, 0);
    f.death().kill_player(seal, a_creature());
    other.send(Opcode::CMSG_REPOP_REQUEST);
    f.tw.tick();
    TF_CHECK_EQ(seal.position.x, 3.0f);  // 22's graveyard first
}

TF_TEST(death_release_is_automatic_after_six_minutes) {
    Fixture f;
    auto client = f.tw.connect();
    auto& player = f.spawn(client, "Aldara");
    f.death().kill_player(player, a_creature());
    f.tw.advance(359s, 1s);
    TF_CHECK(f.death().death_state(player) == IDeath::State::corpse);
    f.tw.advance(2s, 1s);
    TF_CHECK(f.death().is_ghost(player));
}

TF_TEST(death_reclaim_within_three_tiles_with_half_health_and_mana) {
    Fixture f;
    auto client = f.tw.connect();
    auto& player = f.spawn(client, "Aldara", Faction::seal, 10, 10);
    std::vector<PlayerResurrected> revived;
    f.tw.world().events().subscribe<PlayerResurrected>([&](const PlayerResurrected& e) { revived.push_back(e); });

    client.send(Opcode::CMSG_RECLAIM_CORPSE);  // alive
    f.tw.tick();
    TF_CHECK(failure(client) == err(DeathActionError::DEATH_ERR_NOT_GHOST));

    f.death().kill_player(player, a_creature());
    client.send(Opcode::CMSG_REPOP_REQUEST);
    f.tw.tick();
    player.position.x = 13.1f;  // the ghost ran back: 3.1 tiles
    player.position.y = 10.0f;
    client.send(Opcode::CMSG_RECLAIM_CORPSE);
    f.tw.tick();
    TF_CHECK(failure(client) == err(DeathActionError::DEATH_ERR_TOO_FAR));

    player.position.x = 13.0f;  // 3.0 tiles
    client.send(Opcode::CMSG_RECLAIM_CORPSE);
    client.send(Opcode::CMSG_RECLAIM_CORPSE);  // same tick: the second finds it alive
    f.tw.tick();
    TF_CHECK(!f.death().is_dead(player));
    TF_CHECK_EQ(revived.size(), 1u);
    TF_CHECK(failure(client) == err(DeathActionError::DEATH_ERR_NOT_GHOST));
    TF_CHECK_EQ(f.stats->health(player), 50u);
    TF_CHECK_EQ(f.stats->power(player), 100u);
    TF_CHECK_EQ(player.position.x, 13.0f);  // where the ghost stood (walkable)
    TF_CHECK(client.expect(Opcode::SMSG_RESURRECTED).has_value());
}

TF_TEST(death_reclaim_on_unwalkable_spot_uses_the_corpse_position) {
    Fixture f;
    auto client = f.tw.connect();
    auto& player = f.spawn(client, "Aldara", Faction::seal, 10, 10);
    f.death().kill_player(player, a_creature());
    client.send(Opcode::CMSG_REPOP_REQUEST);
    f.tw.tick();
    f.terrain->wall_from = 11.5f;
    f.terrain->wall_to = 12.5f;
    player.position = {0, 12.0f, 10.0f};
    client.send(Opcode::CMSG_RECLAIM_CORPSE);
    f.tw.tick();
    TF_CHECK(!f.death().is_dead(player));
    TF_CHECK_EQ(player.position.x, 10.0f);
}

TF_TEST(death_reclaim_pvp_delays_grow_and_window_resets) {
    Fixture f;
    auto client = f.tw.connect();
    auto killer_client = f.tw.connect();
    auto& player = f.spawn(client, "Aldara", Faction::seal, 10, 10);
    auto& killer = f.spawn(killer_client, "Brujo", Faction::veil, 12, 10);
    auto& death = f.death();

    auto die_release_and_try = [&]() -> std::optional<std::uint8_t> {
        death.kill_player(player, killer.guid());
        f.tw.advance(1100ms);
        client.send(Opcode::CMSG_REPOP_REQUEST);
        f.tw.tick();
        player.position = {0, 10.0f, 10.0f};
        client.take_received();
        client.send(Opcode::CMSG_RECLAIM_CORPSE);
        f.tw.tick();
        return failure(client);
    };

    TF_CHECK(!die_release_and_try().has_value());  // 1st: 0 s
    TF_CHECK(die_release_and_try() == err(DeathActionError::DEATH_ERR_RECLAIM_DELAY));  // 2nd: 30 s
    f.tw.advance(29s, 1s);
    client.send(Opcode::CMSG_RECLAIM_CORPSE);
    f.tw.tick();
    TF_CHECK(!death.is_dead(player));
    TF_CHECK(die_release_and_try() == err(DeathActionError::DEATH_ERR_RECLAIM_DELAY));  // 3rd: 60 s
    f.tw.advance(31s, 1s);
    client.send(Opcode::CMSG_RECLAIM_CORPSE);
    f.tw.tick();
    TF_CHECK(death.is_dead(player));  // still 60 s, not 30
    f.tw.advance(30s, 1s);
    client.send(Opcode::CMSG_RECLAIM_CORPSE);
    f.tw.tick();
    TF_CHECK(!death.is_dead(player));

    f.tw.advance(10min, 1s);  // window over: back to 0 s
    TF_CHECK(!die_release_and_try().has_value());
    TF_CHECK(!death.is_dead(player));
}

TF_TEST(death_spirit_healer_weakness_by_level_and_durability) {
    Fixture f;
    auto healer_entry = 120u;  // the plañidera of 08
    struct Case { std::uint8_t level; std::uint64_t minutes; };
    const Case cases[] = {{10, 0}, {15, 5}, {25, 10}};
    int n = 0;
    for (const auto& c : cases) {
        auto client = f.tw.connect();
        auto& player = f.spawn(client, "Lv" + std::to_string(c.level), Faction::seal, 0, 0, c.level);
        f.death().kill_player(player, a_creature());
        f.tw.advance(1100ms);
        client.send(Opcode::CMSG_REPOP_REQUEST);
        f.tw.tick();
        auto& healer = f.creature_at(player.position.x + 2, player.position.y, healer_entry);
        client.send(Opcode::CMSG_SPIRIT_HEALER_ACTIVATE, [&](ByteBuffer& b) { b.write_u64(healer.guid().raw); });
        f.tw.tick();
        ++n;
        TF_CHECK(!f.death().is_dead(player));
        TF_CHECK_EQ(f.items->spirit_healer_losses, n);
        const float expected = c.minutes ? 0.25f : 1.0f;
        TF_CHECK_EQ(f.death().primary_stat_multiplier(player), expected);
        TF_CHECK_EQ(f.death().damage_done_multiplier(player), expected);
        if (c.minutes) {
            f.tw.advance(std::chrono::minutes(c.minutes) - 1s, 1s);
            TF_CHECK_EQ(f.death().primary_stat_multiplier(player), 0.25f);
            f.tw.advance(2s, 1s);
            TF_CHECK_EQ(f.death().primary_stat_multiplier(player), 1.0f);
        }
    }
}

TF_TEST(death_spirit_healer_rejects_far_wrong_npc_and_the_living) {
    Fixture f;
    auto client = f.tw.connect();
    auto& player = f.spawn(client, "Aldara");
    auto& healer = f.creature_at(0, 2, 120);
    auto& wolf = f.creature_at(0, 1, 42);
    auto activate = [&](ObjectGuid npc) {
        client.send(Opcode::CMSG_SPIRIT_HEALER_ACTIVATE, [&](ByteBuffer& b) { b.write_u64(npc.raw); });
        f.tw.tick();
        return failure(client);
    };
    TF_CHECK(activate(healer.guid()) == err(DeathActionError::DEATH_ERR_NOT_GHOST));
    f.death().kill_player(player, a_creature());
    client.send(Opcode::CMSG_REPOP_REQUEST);
    f.tw.tick();  // ghost at (0, 40)
    TF_CHECK(activate(healer.guid()) == err(DeathActionError::DEATH_ERR_TOO_FAR));
    healer.position = {0, 0, 43};
    TF_CHECK(activate(wolf.guid()) == err(DeathActionError::DEATH_ERR_NO_SPIRIT_HEALER));
    TF_CHECK(!activate(healer.guid()).has_value());
    TF_CHECK(!f.death().is_dead(player));
}

TF_TEST(death_weakness_persists_through_death) {
    Fixture f;
    auto client = f.tw.connect();
    auto& player = f.spawn(client, "Aldara", Faction::seal, 0, 0, 20);
    f.death().kill_player(player, a_creature());
    client.send(Opcode::CMSG_REPOP_REQUEST);
    f.tw.tick();
    auto& healer = f.creature_at(1, 40, 120);
    client.send(Opcode::CMSG_SPIRIT_HEALER_ACTIVATE, [&](ByteBuffer& b) { b.write_u64(healer.guid().raw); });
    f.tw.tick();
    f.death().kill_player(player, a_creature());
    TF_CHECK_EQ(f.death().primary_stat_multiplier(player), 0.25f);
}

TF_TEST(death_return_breath_lasts_five_seconds_and_breaks_on_hostile_action) {
    Fixture f;
    auto client = f.tw.connect();
    auto& player = f.spawn(client, "Aldara");
    TF_CHECK(!f.death().is_protected_from_players(player));
    f.death().kill_player(player, a_creature());
    f.death().resurrect(player, 0.3f);
    TF_CHECK(f.death().is_protected_from_players(player));
    TF_CHECK_EQ(f.stats->health(player), 30u);
    f.tw.advance(4900ms);
    TF_CHECK(f.death().is_protected_from_players(player));
    f.tw.advance(200ms);
    TF_CHECK(!f.death().is_protected_from_players(player));

    f.death().kill_player(player, a_creature());
    f.death().resurrect(player, 0.5f);
    f.death().break_return_breath(player);
    TF_CHECK(!f.death().is_protected_from_players(player));
}
