// Resurrection by another player's spell (R11-R13; cases 10-12, 14) and
// persistence of the death state (R12, R14; cases 9 and 15).
#include "common/db/database.hpp"
#include "game/systems/s07_death/death_data.hpp"
#include "game/systems/s07_death/tests/s07_fakes.hpp"
#include "tests/tf_test.hpp"

#include <chrono>

using namespace tf;
using namespace tf::test::s07;
using namespace std::chrono_literals;

namespace {

ObjectGuid a_creature() { return ObjectGuid::make(GuidType::creature, 999); }

void respond(test::FakeClient& client, ObjectGuid caster, bool accept) {
    client.send(Opcode::CMSG_RESURRECT_RESPONSE, [&](ByteBuffer& b) {
        b.write_u64(caster.raw);
        b.write_u8(accept ? 1 : 0);
    });
}

// Saves `player`, then loads the rows into a fresh Player (as a new login would).
std::unique_ptr<Player> save_and_reload(test::TestWorld& tw, const Player& player) {
    bool saved = false;
    tw.world().characters().save(player, [&](bool ok) { saved = ok; });
    TF_CHECK(saved);
    auto copy = std::make_unique<Player>(player.guid());
    tw.world().characters().load(player.guid(), [&](bool ok, std::vector<CharacterPart::Apply> applies) {
        TF_CHECK(ok);
        for (auto& apply : applies) apply(*copy);
    });
    return copy;
}

}  // namespace

TF_TEST(death_resurrect_request_accept_within_sixty_seconds) {
    Fixture f;
    auto client = f.tw.connect();
    auto priest_client = f.tw.connect();
    auto& player = f.spawn(client, "Aldara", Faction::seal, 10, 10);
    auto& priest = f.spawn(priest_client, "Fray", Faction::seal, 12, 10);

    TF_CHECK(!f.death().request_resurrect(player, priest, 50, 0.35f, 0.35f));  // alive
    f.death().kill_player(player, a_creature());
    client.send(Opcode::CMSG_REPOP_REQUEST);  // works as a ghost too
    f.tw.tick();
    TF_CHECK(f.death().request_resurrect(player, priest, 50, 0.35f, 0.35f));
    auto request = client.expect(Opcode::SMSG_RESURRECT_REQUEST);
    TF_CHECK(request.has_value());
    if (request) {
        ByteBuffer b(std::span(request->payload.data()));
        TF_CHECK_EQ(b.read_u64().value_or(0), priest.guid().raw);
        TF_CHECK_EQ(b.read_string().value_or(""), std::string("Fray"));
        TF_CHECK_EQ(b.read_u32().value_or(0), 50u);
        TF_CHECK_EQ(b.read_u32().value_or(0), 60000u);
    }
    f.tw.advance(59s, 1s);
    respond(client, priest.guid(), true);
    client.send(Opcode::CMSG_RECLAIM_CORPSE);  // same tick: must not apply twice
    f.tw.tick();
    TF_CHECK(!f.death().is_dead(player));
    TF_CHECK_EQ(player.position.x, 10.0f);  // where the corpse lies
    TF_CHECK_EQ(f.stats->health(player), 35u);
    TF_CHECK_EQ(f.items->spirit_healer_losses, 0);
    TF_CHECK_EQ(f.death().primary_stat_multiplier(player), 1.0f);
    TF_CHECK_EQ(client.count(Opcode::SMSG_RESURRECTED), 1u);
}

TF_TEST(death_resurrect_request_expires_after_sixty_seconds) {
    Fixture f;
    auto client = f.tw.connect();
    auto priest_client = f.tw.connect();
    auto& player = f.spawn(client, "Aldara");
    auto& priest = f.spawn(priest_client, "Fray");
    f.death().kill_player(player, a_creature());
    f.death().request_resurrect(player, priest, 50, 0.35f, 0.35f);
    f.tw.advance(61s, 1s);
    client.take_received();
    respond(client, priest.guid(), true);
    f.tw.tick();
    TF_CHECK(failure(client) == err(DeathActionError::DEATH_ERR_REQUEST_EXPIRED));
    TF_CHECK(f.death().is_dead(player));
}

TF_TEST(death_resurrect_request_newest_replaces_and_decline_does_nothing) {
    Fixture f;
    auto client = f.tw.connect();
    auto a_client = f.tw.connect();
    auto b_client = f.tw.connect();
    auto& player = f.spawn(client, "Aldara");
    auto& first = f.spawn(a_client, "Fray");
    auto& second = f.spawn(b_client, "Sor");
    f.death().kill_player(player, a_creature());
    f.death().request_resurrect(player, first, 50, 0.35f, 0.35f);
    f.death().request_resurrect(player, second, 50, 0.35f, 0.35f);
    client.take_received();
    respond(client, first.guid(), true);
    f.tw.tick();
    TF_CHECK(failure(client) == err(DeathActionError::DEATH_ERR_NO_REQUEST));
    respond(client, second.guid(), false);
    f.tw.tick();
    TF_CHECK(f.death().is_dead(player));
    respond(client, second.guid(), true);  // the declined offer is gone
    f.tw.tick();
    TF_CHECK(failure(client) == err(DeathActionError::DEATH_ERR_NO_REQUEST));
}

TF_TEST(death_resurrect_request_rejects_enemy_faction_and_dead_casters) {
    Fixture f;
    auto client = f.tw.connect();
    auto enemy_client = f.tw.connect();
    auto dead_client = f.tw.connect();
    auto& player = f.spawn(client, "Aldara", Faction::seal);
    auto& enemy = f.spawn(enemy_client, "Velado", Faction::veil);
    auto& dead_priest = f.spawn(dead_client, "Fray", Faction::seal);
    f.death().kill_player(player, a_creature());
    f.death().kill_player(dead_priest, a_creature());
    TF_CHECK(!f.death().request_resurrect(player, enemy, 50, 0.35f, 0.35f));
    TF_CHECK(!f.death().request_resurrect(player, dead_priest, 50, 0.35f, 0.35f));
    TF_CHECK_EQ(client.count(Opcode::SMSG_RESURRECT_REQUEST), 0u);
}

TF_TEST(death_persistence_ghost_survives_a_restart_with_its_corpse) {
    Fixture f;
    auto client = f.tw.connect();
    auto& player = f.spawn(client, "Aldara", Faction::seal, 10, 12, 20);
    f.death().kill_player(player, a_creature());
    client.send(Opcode::CMSG_REPOP_REQUEST);
    f.tw.tick();
    auto copy = save_and_reload(f.tw, player);
    TF_CHECK(f.death().is_ghost(*copy));
    const auto* death = copy->get<death::DeathComponent>();
    TF_CHECK(death != nullptr);
    if (death) {
        TF_CHECK_EQ(death->corpse.x, 10.0f);
        TF_CHECK_EQ(death->corpse.y, 12.0f);
    }
}

TF_TEST(death_persistence_weakness_keeps_remaining_time) {
    Fixture f;
    auto client = f.tw.connect();
    auto& player = f.spawn(client, "Aldara", Faction::seal, 0, 0, 20);  // 10 minutes
    f.death().kill_player(player, a_creature());
    client.send(Opcode::CMSG_REPOP_REQUEST);
    f.tw.tick();
    auto& healer = f.creature_at(1, 40, 7001);
    client.send(Opcode::CMSG_SPIRIT_HEALER_ACTIVATE, [&](ByteBuffer& b) { b.write_u64(healer.guid().raw); });
    f.tw.tick();
    f.tw.advance(6min, 1s);  // 4 minutes left
    auto copy = save_and_reload(f.tw, player);
    const auto* death = copy->get<death::DeathComponent>();
    TF_CHECK(death != nullptr);
    if (death) {
        TF_CHECK(death->weakness_remaining_ms <= 240'000u);
        TF_CHECK(death->weakness_remaining_ms > 239'000u);
    }
    TF_CHECK(!f.death().is_dead(*copy));
}

TF_TEST(death_persistence_old_corpse_comes_back_as_ghost) {
    Fixture f;
    auto client = f.tw.connect();
    auto& player = f.spawn(client, "Aldara", Faction::seal, 10, 12);
    f.death().kill_player(player, a_creature());
    bool saved = false;
    f.tw.world().characters().save(player, [&](bool ok) { saved = ok; });
    TF_CHECK(saved);
    f.tw.characters_db()
        .prepare("UPDATE character_death SET died_at = ?1 WHERE guid = ?2")
        .bind(1, db::unix_now() - 400)  // 6 min 40 s ago
        .bind(2, static_cast<std::int64_t>(player.guid().counter()))
        .run();
    player.remove<death::DeathComponent>();
    f.tw.world().characters().load(player.guid(), [&](bool ok, std::vector<CharacterPart::Apply> applies) {
        TF_CHECK(ok);
        for (auto& apply : applies) apply(player);
    });
    TF_CHECK(f.death().death_state(player) == IDeath::State::corpse);
    client.take_received();
    f.tw.world().events().publish(PlayerEnteredWorld{player.guid(), false});
    TF_CHECK(f.death().is_ghost(player));
    TF_CHECK_EQ(player.position.y, 40.0f);  // at the graveyard
    TF_CHECK(client.expect(Opcode::SMSG_CORPSE_LOCATION).has_value());
}
