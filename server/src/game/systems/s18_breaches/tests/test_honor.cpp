// Honor and world PvP (R38-R44, cases 22-25 of docs/sistemas/18-brechas-y-jcj.md).
#include "game/systems/s18_breaches/honor.hpp"
#include "game/systems/s18_breaches/tests/breach_fixture.hpp"

using namespace tf;
using namespace tf::test::s18;

namespace {

void kill(Fixture& f, Player& victim, Player& killer) {
    f.tw.world().events().publish(PlayerDied{victim.guid(), killer.guid()});
    f.tw.tick();
}

struct HonorPacket {
    std::uint32_t total = 0;
    std::int32_t delta = 0;
    std::uint8_t source = 0;
    std::string victim;
    std::uint8_t dr_percent = 0;
};

std::optional<HonorPacket> last_honor_packet(test::FakeClient& client) {
    std::optional<HonorPacket> last;
    while (auto packet = client.expect(Opcode::SMSG_HONOR_UPDATE)) {
        auto& p = packet->payload;
        HonorPacket h;
        h.total = p.read_u32().value_or(0);
        p.read_u32();
        p.read_u32();
        p.read_u32();
        h.delta = p.read_i32().value_or(0);
        h.source = p.read_u8().value_or(0);
        h.victim = p.read_string().value_or("");
        h.dr_percent = p.read_u8().value_or(0);
        last = h;
    }
    return last;
}

}  // namespace

TF_TEST(s18_honor_diminishing_returns_per_victim) {
    Fixture f;
    auto killer = f.spawn("Cazadora", 20, Faction::seal);
    auto victim = f.spawn("Presa", 20, Faction::veil, 3, 5);
    const std::uint32_t expected[] = {20, 35, 45, 50, 50, 50};  // 100, 75, 50, 25, 0, 0 % of 20 (case 22)
    for (std::uint32_t total : expected) {
        kill(f, *victim.player, *killer.player);
        TF_CHECK_EQ(f.honor().honor(*killer.player), total);
    }
    auto packet = last_honor_packet(killer.client);
    TF_CHECK(packet.has_value());
    if (packet) {
        TF_CHECK_EQ(packet->source, static_cast<std::uint8_t>(HonorSource::HONOR_SOURCE_KILL));
        TF_CHECK_EQ(packet->victim, std::string("Presa"));
        TF_CHECK_EQ(packet->dr_percent, 0);
    }
    TF_CHECK_EQ(f.honor().honorable_kills(*killer.player), 6u);
    TF_CHECK_EQ(f.db_int("SELECT COUNT(*) FROM pvp_kill_log"), 6);
    TF_CHECK_EQ(f.db_int("SELECT honor_total FROM character_pvp"), 50);
}

TF_TEST(s18_honor_none_for_gray_victims_allies_or_creatures) {
    Fixture f;
    auto killer = f.spawn("Veterana", 30, Faction::seal);
    auto gray = f.spawn("Novato", 15, Faction::veil, 3, 5);  // gray for level 30 (fake: level - 10)
    auto ally = f.spawn("Aliado", 30, Faction::seal);
    kill(f, *gray.player, *killer.player);  // case 23
    kill(f, *ally.player, *killer.player);
    f.tw.world().events().publish(PlayerDied{gray.player->guid(), ObjectGuid::make(GuidType::creature, 5)});
    f.tw.tick();
    TF_CHECK_EQ(f.honor().honor(*killer.player), 0u);
    TF_CHECK_EQ(f.honor().honorable_kills(*killer.player), 0u);
    TF_CHECK_EQ(f.db_int("SELECT COUNT(*) FROM pvp_kill_log"), 0);
}

TF_TEST(s18_honor_none_right_after_resurrection) {
    Fixture f;
    auto killer = f.spawn("Cazadora", 20, Faction::seal);
    auto victim = f.spawn("Presa", 20, Faction::veil, 3, 5);
    f.tw.world().events().publish(PlayerResurrected{victim.player->guid()});
    f.at(f.clock->now + 30);
    kill(f, *victim.player, *killer.player);
    TF_CHECK_EQ(f.honor().honor(*killer.player), 0u);
    f.at(f.clock->now + 31);  // 61 s after resurrecting
    kill(f, *victim.player, *killer.player);
    TF_CHECK_EQ(f.honor().honor(*killer.player), 20u);
}

TF_TEST(s18_honor_kill_trading_stops_honor_and_raises_an_alert) {
    Fixture f;
    auto a = f.spawn("Ana", 20, Faction::seal);
    auto b = f.spawn("Beto", 20, Faction::veil, 3, 5);
    for (int i = 0; i < 10; ++i) {
        if (i % 2 == 0) kill(f, *b.player, *a.player);
        else kill(f, *a.player, *b.player);
    }
    TF_CHECK_EQ(f.trade_alerts, 0);
    const auto before = f.honor().honor(*a.player);
    kill(f, *b.player, *a.player);  // 11th kill between them (case 24)
    TF_CHECK_EQ(f.trade_alerts, 1);
    TF_CHECK_EQ(f.honor().honor(*a.player), before);
    kill(f, *a.player, *b.player);
    TF_CHECK_EQ(f.trade_alerts, 1);  // one alert per pair, not one per kill

    // After 24 hours the pair starts clean.
    f.at(f.clock->now + 86400 + 1);
    kill(f, *b.player, *a.player);
    TF_CHECK_EQ(f.honor().honor(*a.player), before + 20);
}

TF_TEST(s18_honor_is_shared_with_the_group_nearby) {
    Fixture f;
    auto killer = f.spawn("Lider", 20, Faction::seal);
    auto near = f.spawn("Cerca", 20, Faction::seal);
    auto far = f.spawn("Lejos", 20, Faction::seal);
    auto victim = f.spawn("Presa", 20, Faction::veil, 3, 5);
    far.player->position.x = 500.0f;
    victim.player->position.x = 10.0f;
    for (auto* p : {killer.player, near.player, far.player}) f.social->group_of[p->guid().raw] = 7;
    kill(f, *victim.player, *killer.player);
    TF_CHECK_EQ(f.honor().honor(*killer.player), 10u);
    TF_CHECK_EQ(f.honor().honor(*near.player), 10u);
    TF_CHECK_EQ(f.honor().honor(*far.player), 0u);
}

TF_TEST(s18_honor_daily_cap_of_distinct_victims) {
    Fixture f;
    auto killer = f.spawn("Implacable", 20, Faction::seal);
    for (int i = 0; i < 51; ++i) {
        auto victim = f.spawn("Victima" + std::to_string(i), 20, Faction::veil, 3, 5);
        kill(f, *victim.player, *killer.player);
    }
    TF_CHECK_EQ(f.honor().honor(*killer.player), 50u * 20);  // the 51st gives nothing (R43)
}

TF_TEST(s18_honor_add_honor_through_the_contract_is_saved_and_sent) {
    Fixture f;
    auto hero = f.spawn("Aldara");
    f.honor().add_honor(*hero.player, 33);
    TF_CHECK_EQ(f.honor().honor(*hero.player), 33u);
    TF_CHECK_EQ(f.honor().season_honor(*hero.player), 33u);
    auto packet = last_honor_packet(hero.client);
    TF_CHECK(packet && packet->total == 33 && packet->delta == 33);
    TF_CHECK_EQ(f.db_int("SELECT honor_total FROM character_pvp"), 33);

    // The character part loads it back (24 loads every part at login).
    bool loaded = false;
    f.tw.world().characters().load(hero.player->guid(), [&](bool ok, std::vector<CharacterPart::Apply> parts) {
        loaded = ok;
        Player copy(hero.player->guid());
        for (auto& apply : parts) apply(copy);
        TF_CHECK_EQ(f.honor().honor(copy), 33u);
    });
    TF_CHECK(loaded);
}

TF_TEST(s18_honor_killing_an_enemy_civilian_is_dishonorable) {
    Fixture f;
    auto content = breaches::load_breach_content(f.tw.world().content());
    TF_CHECK(content.has_value());
    if (!content) return;
    content->honor.civilian_creature_entries = {77};
    breaches::HonorService service(f.tw.world(), *content, [&] { return f.clock->now; });
    auto hero = f.spawn("Bruta");
    service.add_honor(*hero.player, 80);

    auto civilian = std::make_unique<Creature>(ObjectGuid::make(GuidType::creature, f.tw.world().next_counter(GuidType::creature)));
    civilian->entry = 77;
    civilian->faction = Faction::veil;
    const ObjectGuid guid = civilian->guid();
    f.tw.world().add_creature(std::move(civilian));
    service.on_creature_killed(guid, 77, hero.player->guid());  // case 25
    TF_CHECK_EQ(service.season_honor(*hero.player), 30u);
    TF_CHECK_EQ(service.honor(*hero.player), 80u);  // total honor is kept
    TF_CHECK_EQ(hero.player->get<breaches::PvpState>()->dishonorable_kills_total, 1u);
    service.on_creature_killed(guid, 78, hero.player->guid());  // not a civilian
    TF_CHECK_EQ(service.season_honor(*hero.player), 30u);
}
