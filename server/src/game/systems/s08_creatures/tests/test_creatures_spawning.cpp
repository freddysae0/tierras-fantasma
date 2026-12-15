// System 08: content, spawning, spawn points, respawn and corpses
// (docs/sistemas/08-criaturas-y-pnj.md, R1-R8, R22 and test cases 1-7, 24).
#include "game/systems/s08_creatures/tests/creatures_fakes.hpp"
#include "tests/tf_test.hpp"

#include <fstream>
#include <set>

using namespace tf;
using namespace tf::s08;
using namespace tf::s08::test;
using namespace std::chrono_literals;

namespace {

nlohmann::json read_data(const std::string& name) {
    std::ifstream in(std::filesystem::path(TF_DATA_DIR) / "s08_creatures" / name);
    return nlohmann::json::parse(in);
}

ContentFiles real_files() {
    return {read_data("creature_templates.json"), read_data("creature_ranks.json"), read_data("creature_damage.json"),
            read_data("gossip_menus.json"), read_data("creature_spawns.json"), read_data("../s06_spells/trainers.json")};
}

SpawnPoint point_at(std::uint64_t id, std::uint32_t entry, float x, float y, std::uint32_t respawn_secs = 0) {
    SpawnPoint p;
    p.spawn_id = id;
    p.entry = entry;
    p.position = {0, x, y, Facing::south};
    p.level_min = p.level_max = 5;
    p.respawn_secs = respawn_secs;
    return p;
}

std::size_t count_entry(World& world, std::uint32_t entry) {
    std::size_t n = 0;
    world.for_each_creature([&](Creature& c) { n += c.entry == entry ? 1 : 0; });
    return n;
}

}  // namespace

TF_TEST(creatures_data_loads_the_real_content) {
    tf::test::TestWorld tw({"s08_creatures"});
    TF_CHECK(tw.installed_ok());
    auto* creatures = tw.world().services().get<ICreatures>();
    TF_CHECK(creatures != nullptr);
    if (!creatures) return;
    const auto* wolf = creatures->info(1);
    TF_CHECK(wolf && wolf->name == "Lobo gris" && wolf->min_level == 2 && wolf->max_level == 8);
    const auto* vendor = creatures->info(102);
    TF_CHECK(vendor && (vendor->npc_flags & static_cast<std::uint32_t>(NpcFlag::vendor)) != 0);
    const auto* guard = creatures->info(101);
    TF_CHECK(guard && has_extra_flag(*guard, CreatureFlagExtra::guard) && has_extra_flag(*guard, CreatureFlagExtra::no_xp));
    const auto* boss = creatures->info(12);
    TF_CHECK(boss && boss->rank == 3);
    TF_CHECK(creatures->info(9999) == nullptr);
}

TF_TEST(creatures_data_rejects_invalid_templates) {
    auto files = real_files();
    files.templates["templates"][0]["level_min"] = 9;  // > level_max
    CreatureData broken;
    std::vector<std::string> errors;
    TF_CHECK(!broken.load(files, errors));
    TF_CHECK(!errors.empty());

    auto guard_files = real_files();
    for (auto& t : guard_files.templates["templates"]) {
        if (t["entry"] == 101) t["flags_extra"] = nlohmann::json::array({"GUARD"});  // gives xp and loot: R21
    }
    CreatureData guard;
    errors.clear();
    TF_CHECK(!guard.load(guard_files, errors));

    auto spawn_files = real_files();
    spawn_files.spawns["fixed"][0]["entry"] = 4242;  // unknown template
    CreatureData spawns;
    errors.clear();
    TF_CHECK(!spawns.load(spawn_files, errors));

    CreatureData ok;
    errors.clear();
    TF_CHECK(ok.load(real_files(), errors));
}

TF_TEST(creatures_spawn_initializes_stats_and_announces_it) {
    Fixture f;
    std::vector<ObjectGuid> spawned, despawned;
    f.tw.world().events().subscribe<EntitySpawned>([&](const EntitySpawned& e) { spawned.push_back(e.entity); });
    f.tw.world().events().subscribe<EntityDespawned>([&](const EntityDespawned& e) { despawned.push_back(e.entity); });

    Creature& wolf = f.spawn(1, 10, 10);
    TF_CHECK(wolf.level >= 2 && wolf.level <= 8);
    TF_CHECK(wolf.faction == Faction::none);
    TF_CHECK(wolf.radius == 0.35f);
    TF_CHECK_EQ(f.stats->init_calls, 1);
    TF_CHECK_EQ(spawned.size(), 1u);
    TF_CHECK(f.tw.world().find_creature(wolf.guid()) == &wolf);

    Creature& guard = f.spawn(101, 20, 20);
    TF_CHECK(guard.faction == Faction::seal);
    TF_CHECK_EQ(f.stats->unit(guard).rank, 1);
    TF_CHECK(f.service().has_npc_flag(guard, NpcFlag::guard));
    TF_CHECK(!f.service().has_npc_flag(guard, NpcFlag::vendor));

    const auto guid = wolf.guid();
    f.service().despawn(guid);
    TF_CHECK(f.tw.world().find_creature(guid) == nullptr);
    TF_CHECK_EQ(despawned.size(), 1u);
    TF_CHECK(f.service().spawn(4242, {}) == nullptr);
}

TF_TEST(creatures_attack_info_scales_with_level_and_rank) {
    Fixture f;
    Creature& wolf = f.spawn(1, 0, 0, 10);
    const auto attack = f.service().attack_info(wolf);
    TF_CHECK_EQ(attack.min_damage, 12u);
    TF_CHECK_EQ(attack.max_damage, 18u);
    TF_CHECK_EQ(attack.attack_time_ms, 2000u);
    Creature& chief = f.spawn(9, 5, 0, 20);  // elite: x1.5
    const auto elite = f.service().attack_info(chief);
    TF_CHECK_EQ(elite.min_damage, 42u);
    TF_CHECK_EQ(elite.max_damage, 60u);
}

TF_TEST(creatures_spawn_points_are_deterministic_walkable_and_clear_of_graveyards) {
    Fixture f;
    f.terrain->pois = {
        {1, PoiKind::start_location, 0, 100, 100, 1, Faction::seal, 1},
        {2, PoiKind::graveyard, 0, 130, 100, 1, Faction::none, 0},
        {3, PoiKind::capital, 0, 400, 400, 2, Faction::veil, 2},
    };
    f.terrain->blocked = [](float x, float) { return x > 140 && x < 150; };  // a river
    f.terrain->region_level = 3;

    const auto first = f.service().generate_spawn_points();
    const auto second = f.service().generate_spawn_points();
    TF_CHECK(!first.empty());
    TF_CHECK_EQ(first.size(), second.size());
    bool same = first.size() == second.size();
    for (std::size_t i = 0; same && i < first.size(); ++i) {
        same = first[i].spawn_id == second[i].spawn_id && first[i].entry == second[i].entry &&
               first[i].position.x == second[i].position.x && first[i].position.y == second[i].position.y &&
               first[i].level_min == second[i].level_min && first[i].level_max == second[i].level_max;
    }
    TF_CHECK(same);

    std::set<std::uint64_t> ids;
    bool walkable = true, clear = true, wolf_levels = true, veil_npcs = false, seal_capital_npcs = false;
    for (const auto& p : first) {
        ids.insert(p.spawn_id);
        walkable = walkable && f.terrain->is_walkable(0, p.position.x, p.position.y);
        const bool spirit_healer = p.entry == 120;
        if (!spirit_healer && f.service().data().find(p.entry)->info.npc_flags == 0) {
            clear = clear && std::hypot(p.position.x - 130, p.position.y - 100) >= 10.0f;
        }
        if (p.entry == 1) wolf_levels = wolf_levels && p.level_min == 3 && p.level_max == 6;  // [2,8] x [3,6]
        if (p.entry == 111) veil_npcs = true;
        if (p.entry == 101) seal_capital_npcs = true;
    }
    TF_CHECK_EQ(ids.size(), first.size());  // unique ids
    TF_CHECK(walkable);
    TF_CHECK(clear);
    TF_CHECK(wolf_levels);
    TF_CHECK(veil_npcs);           // the Velo capital got its guards
    TF_CHECK(!seal_capital_npcs);  // there is no Sello capital in this world

    f.terrain->world_seed = 43;  // another world, other places
    const auto other = f.service().generate_spawn_points();
    TF_CHECK(other.empty() || other[0].spawn_id != first[0].spawn_id);
}

// The flight master goes 6 tiles south of the start: beyond a river it would
// stand on dry land, but nobody could walk up to it.
TF_TEST(creatures_fixed_npcs_stay_on_the_near_side_of_a_river) {
    Fixture f;
    f.terrain->pois = {{1, PoiKind::start_location, 0, 100.5f, 100.5f, 1, Faction::seal, 1}};
    auto flight_master = [&]() -> Position {
        for (const auto& p : f.service().generate_spawn_points()) {
            if (p.entry == 130) return p.position;
        }
        return {};
    };
    TF_CHECK_EQ(flight_master().x, 100.5f);  // nothing in the way: where it was designed
    TF_CHECK_EQ(flight_master().y, 106.5f);
    f.terrain->water = [](float, float y) { return y >= 104.0f && y < 106.0f; };  // 3 tiles away: S28
    TF_CHECK_EQ(flight_master().x, 100.5f);
    TF_CHECK_EQ(flight_master().y, 103.5f);
}

TF_TEST(creatures_populate_on_first_tick) {
    Fixture f;
    f.terrain->pois = {{1, PoiKind::start_location, 0, 100, 100, 1, Faction::veil, 2}};
    f.tw.tick();
    TF_CHECK(f.service().populated());
    TF_CHECK(!f.service().spawn_points().empty());
    std::size_t alive = 0;
    f.tw.world().for_each_creature([&](Creature&) { ++alive; });
    TF_CHECK_EQ(alive, f.service().spawn_points().size());
}

// R6 and R22: the corpse stays, disappears, and the creature comes back on time.
TF_TEST(creatures_respawn_after_corpse_and_timer) {
    Fixture f("Creatures.CorpseSeconds = 60");
    f.service().add_spawn_point(point_at(7, 1, 10, 10));  // normal rank: 240 s
    f.tw.tick();
    TF_CHECK_EQ(count_entry(f.tw.world(), 1), 1u);
    const auto first = f.service().spawn_points()[0].alive;
    TF_CHECK(!first.empty());

    f.tw.world().events().publish(CreatureKilled{first, 1, 5, {}, {}});
    TF_CHECK(f.service().is_corpse(first));
    f.tw.advance(30s, 1000ms);
    TF_CHECK(f.tw.world().find_creature(first) != nullptr);  // corpse for the loot
    f.tw.advance(31s, 1000ms);
    TF_CHECK(f.tw.world().find_creature(first) == nullptr);  // corpse gone at 60 s
    TF_CHECK_EQ(count_entry(f.tw.world(), 1), 0u);
    f.tw.advance(170s, 1000ms);                              // 231 s after death
    TF_CHECK_EQ(count_entry(f.tw.world(), 1), 0u);
    f.tw.advance(10s, 1000ms);                               // 241 s
    TF_CHECK_EQ(count_entry(f.tw.world(), 1), 1u);
    const auto second = f.service().spawn_points()[0].alive;
    TF_CHECK(!second.empty() && second != first);
    if (Creature* c = f.tw.world().find_creature(second)) TF_CHECK(c->level == 5);
}

TF_TEST(creatures_corpse_looted_disappears_after_a_minute) {
    Fixture f;
    Creature& wolf = f.spawn(1, 0, 0);
    const auto guid = wolf.guid();
    f.tw.tick();
    f.tw.world().events().publish(CreatureKilled{guid, 1, wolf.level, {}, {}});
    f.tw.advance(30s, 1000ms);
    TF_CHECK(f.tw.world().find_creature(guid) != nullptr);
    f.service().corpse_looted(guid);
    f.tw.advance(59s, 1000ms);
    TF_CHECK(f.tw.world().find_creature(guid) != nullptr);
    f.tw.advance(2s, 1000ms);
    TF_CHECK(f.tw.world().find_creature(guid) == nullptr);
}

// R8: a player standing on the spot delays the respawn 10 s, up to 3 times.
TF_TEST(creatures_respawn_waits_for_players_on_the_spot) {
    Fixture f("Creatures.CorpseSeconds = 1");
    f.service().add_spawn_point(point_at(8, 1, 10, 10, 20));
    f.tw.tick();
    const auto first = f.service().spawn_points()[0].alive;
    auto client = f.tw.connect();
    f.tw.spawn_player(client, {.name = "Aldara", .level = 5, .position = {0, 11, 10, Facing::south}});
    f.tw.world().events().publish(CreatureKilled{first, 1, 5, {}, {}});
    f.tw.advance(21s, 500ms);
    TF_CHECK_EQ(count_entry(f.tw.world(), 1), 0u);  // delayed once
    f.tw.advance(20s, 500ms);
    TF_CHECK_EQ(count_entry(f.tw.world(), 1), 0u);  // three delays: 50 s
    f.tw.advance(10s, 500ms);
    TF_CHECK_EQ(count_entry(f.tw.world(), 1), 1u);  // after the third, it appears anyway
}

// R7: rare timers are saved and survive a restart.
TF_TEST(creatures_rare_respawn_timer_is_persisted) {
    Fixture f;
    f.service().add_spawn_point(point_at(9, 11, 10, 10));  // La Santa Compaña, rare elite
    f.tw.tick();
    const auto rare = f.service().spawn_points()[0].alive;
    TF_CHECK(!rare.empty());
    f.tw.world().events().publish(CreatureKilled{rare, 11, 20, {}, {}});
    auto rows = f.tw.characters_db().prepare("SELECT respawn_at, rank FROM creature_respawn WHERE spawn_id = 9");
    TF_CHECK(rows.step());
    TF_CHECK(rows.column_int(0) >= db::unix_now() + 7200 - 2);
    TF_CHECK_EQ(rows.column_int(1), 2);

    // "Restart": a new world whose database already has the timer.
    Fixture g;
    g.tw.characters_db().prepare("INSERT INTO creature_respawn (map, spawn_id, respawn_at, rank) VALUES (0, 9, ?1, 2)")
        .bind(1, db::unix_now() + 3600)
        .run();
    g.service().add_spawn_point(point_at(9, 11, 10, 10));
    g.tw.tick();
    TF_CHECK_EQ(count_entry(g.tw.world(), 11), 0u);
    TF_CHECK(g.service().spawn_points()[0].respawn_at_ms >= g.tw.world().now_ms() + 3500 * 1000ull);
}

TF_TEST(creatures_shutdown_saves_long_timers) {
    Fixture f("Creatures.CorpseSeconds = 1");
    f.service().add_spawn_point(point_at(10, 1, 10, 10, 600));
    f.service().add_spawn_point(point_at(11, 1, 20, 10, 30));
    f.tw.tick();
    for (const auto& p : f.service().spawn_points()) f.tw.world().events().publish(CreatureKilled{p.alive, 1, 5, {}, {}});
    f.tw.advance(2s);
    f.service().shutdown();
    auto rows = f.tw.characters_db().prepare("SELECT spawn_id FROM creature_respawn ORDER BY spawn_id");
    TF_CHECK(rows.step());
    TF_CHECK_EQ(rows.column_int(0), 10);  // 600 s: saved
    TF_CHECK(!rows.step());               // 30 s: not worth it
}
