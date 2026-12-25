// What thousands of creatures cost (R24, R25), and the bounded path search.
#include "common/metrics.hpp"
#include "game/systems/s08_creatures/tests/creatures_fakes.hpp"
#include "tests/tf_test.hpp"

#include <chrono>
#include <cstdio>
#include <map>
#include <string>

using namespace tf;
using namespace tf::s08;
using namespace tf::s08::test;
using namespace std::chrono_literals;

TF_TEST(creatures_far_from_everybody_are_not_visited) {
    Fixture f;
    f.tw.tick();
    Creature& far = f.spawn(2, 500, 500, 5);
    Creature& near = f.spawn(2, 0, 0, 5);
    auto client = f.tw.connect();
    Player& player = f.tw.spawn_player(client, {.name = "Aldara", .level = 60, .position = {0, 30, 0, Facing::south}});
    f.tw.advance(2s);
    TF_CHECK(f.state(far).asleep && !f.state(near).asleep);
    const auto awake = f.service().awake_count();
    // A blow from out of sight wakes it...
    f.tw.world().events().publish(DamageDealt{player.guid(), far.guid(), 1, DamageSchool::physical, 0, false});
    TF_CHECK_EQ(f.service().awake_count(), awake + 1);
    // ...and so does somebody coming close.
    f.move(player, 480, 500);
    f.tw.advance(1100ms);
    TF_CHECK(!f.state(far).asleep);
}

TF_TEST(creatures_path_search_is_bounded) {
    Pathfinder paths(100, 150);
    const TileWalkableFn closed = [](int x, int y) { return !((std::abs(x) == 20 && std::abs(y) <= 20) || (std::abs(y) == 20 && std::abs(x) <= 20)); };
    std::vector<PathPoint> way;
    paths.begin_tick();
    TF_CHECK(paths.find({0.5f, 0.5f}, {30.5f, 0.5f}, closed, way) == PathResult::none);  // walled in, given up at 100 nodes
    TF_CHECK_EQ(paths.nodes_left(), 50u);
    TF_CHECK(paths.find({0.5f, 0.5f}, {30.5f, 0.5f}, closed, way) == PathResult::none);  // the last one may go over, by itself
    TF_CHECK(paths.find({0.5f, 0.5f}, {30.5f, 0.5f}, closed, way) == PathResult::deferred);  // the tick is spent
    paths.begin_tick();
    TF_CHECK(paths.find({0.5f, 0.5f}, {3.5f, 0.5f}, closed, way) == PathResult::found);
}

// A closed room: there is really no way, and only then it gives up.
TF_TEST(creatures_without_any_way_evade) {
    Fixture f;
    f.tw.tick();
    Creature& wolf = f.spawn(1, 0.5f, 0.5f, 6);
    auto client = f.tw.connect();
    Player& player = f.tw.spawn_player(client, {.name = "Aldara", .level = 6, .position = {0, 8.5f, 0.5f, Facing::south}});
    f.terrain->blocked = [](float x, float y) { return std::max(std::abs(x - 8.5f), std::abs(y - 0.5f)) > 2 && std::max(std::abs(x - 8.5f), std::abs(y - 0.5f)) < 4; };
    int evasions = 0;
    f.tw.world().events().subscribe<CreatureEvaded>([&](const CreatureEvaded&) { ++evasions; });
    f.tw.world().events().publish(DamageDealt{player.guid(), wolf.guid(), 5, DamageSchool::physical, 0, false});
    f.tw.advance(1s);
    TF_CHECK_EQ(evasions, 1);
}

// 6000 creatures and 50 players, with the systems that visit creatures. The
// limit is loose (a busy machine, a Debug build): what counts is the number.
TF_TEST(creatures_load_6000_with_50_players) {
    tf::test::TestWorld tw({"s03_stats", "s05_combat", "s06_spells", "s08_creatures", "s21_movement"});
    tw.tick();
    auto& service = *static_cast<CreaturesService*>(tw.world().services().get<ICreatures>());
    constexpr int kSide = 78;  // 6084 creatures, one every 12 tiles
    for (int i = 0; i < kSide * kSide; ++i) {
        service.spawn(i % 2 == 0 ? 1 : 2, {0, 100.0f + 12.0f * static_cast<float>(i % kSide), 100.0f + 12.0f * static_cast<float>(i / kSide), Facing::south});
    }
    std::vector<tf::test::FakeClient> clients;
    std::vector<Player*> players;
    for (std::uint32_t i = 0; i < 50; ++i) {
        clients.push_back(tw.connect());
        const float x = 150.0f + 90.0f * static_cast<float>(i % 10), y = 150.0f + 180.0f * static_cast<float>(i / 10);
        players.push_back(&tw.spawn_player(clients.back(), {.name = "Jugador" + std::string(1, static_cast<char>('a' + i / 26)) + static_cast<char>('a' + i % 26),
                                                            .level = 10, .position = {0, x, y, Facing::south}, .account_id = i + 1}));
        tw.world().events().publish(PlayerEnteredWorld{players.back()->guid(), false});
    }
    tw.advance(3s);  // everybody far away falls asleep
    std::size_t fighting = 0;
    tw.world().for_each_creature([&](Creature& c) { fighting += service.in_combat(c) ? 1 : 0; });
    // Each tick apart: the whole world, and system 08 alone (its own counter).
    using Clock = std::chrono::steady_clock;
    double total = 0, worst = 0;
    constexpr int kTicks = 200;
    const std::string systems[] = {"s03_stats", "s05_combat", "s06_spells", "s08_creatures", "s21_movement"};
    auto cost = [](const std::string& system) { return metrics().counter("system." + system + ".update_us"); };
    std::map<std::string, std::uint64_t> costs;
    for (const auto& system : systems) costs[system] = cost(system);
    for (int i = 0; i < kTicks; ++i) {
        const auto start = Clock::now();
        tw.tick();
        const double ms = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
        total += ms;
        worst = std::max(worst, ms);
    }
    for (const auto& system : systems) {
        std::printf("    %s %.2f ms\n", system.c_str(), static_cast<double>(cost(system) - costs[system]) / 1000.0 / kTicks);
    }
    double alone = 0;
    for (int i = 0; i < kTicks; ++i) {
        const auto start = Clock::now();
        service.update(50ms);
        alone += std::chrono::duration<double, std::milli>(Clock::now() - start).count();
    }
    std::printf("    %zu creatures (%zu awake, %zu fighting), 50 players: tick %.2f ms on average, %.2f ms the worst; 08 alone %.2f ms\n",
                service.creature_count(), service.awake_count(), fighting, total / kTicks, worst, alone / kTicks);
    TF_CHECK(service.awake_count() < service.creature_count() / 2);
    TF_CHECK(alone / kTicks < 50.0);
}
