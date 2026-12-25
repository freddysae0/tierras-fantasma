#include "tf_test.hpp"

#include "common/tick.hpp"

#include <chrono>

using namespace std::chrono_literals;
using Clock = std::chrono::steady_clock;

TF_TEST(tick_on_time_schedules_next_tick_one_period_later) {
    const auto start = Clock::time_point{} + 1000ms;
    const auto plan = tf::plan_next_tick(start, start + 10ms, 50ms);
    TF_CHECK(plan.next_start == start + 50ms);
    TF_CHECK(!plan.overrun);
}

TF_TEST(tick_overrun_starts_next_tick_now_without_catching_up) {
    const auto start = Clock::time_point{} + 1000ms;
    const auto finished = start + 130ms;  // took longer than the 50 ms budget
    const auto plan = tf::plan_next_tick(start, finished, 50ms);
    TF_CHECK(plan.overrun);
    TF_CHECK(plan.next_start == finished);  // no burst of "missed" ticks
}

TF_TEST(tick_exactly_on_budget_is_not_an_overrun) {
    const auto start = Clock::time_point{} + 1000ms;
    const auto plan = tf::plan_next_tick(start, start + 50ms, 50ms);
    TF_CHECK(!plan.overrun);
    TF_CHECK(plan.next_start == start + 50ms);
}

TF_TEST(tick_stats_track_count_average_max_and_overruns) {
    tf::TickStats stats;
    stats.record(10ms, false);
    stats.record(30ms, false);
    stats.record(80ms, true);
    TF_CHECK_EQ(stats.ticks(), 3ull);
    TF_CHECK_EQ(stats.overruns(), 1ull);
    TF_CHECK(stats.max() == 80ms);
    TF_CHECK(stats.average() == 40ms);
    stats.reset();
    TF_CHECK_EQ(stats.ticks(), 0ull);
}

TF_TEST(test_runner_shards_are_read_from_the_command_line) {
    const auto shard = tf::test::parse_shard("2/4");
    TF_CHECK(shard.has_value());
    if (shard) TF_CHECK(shard->index == 2 && shard->count == 4);
    for (const auto* wrong : {"", "0/4", "5/4", "2", "2-4", "2/4x", "a/b"}) TF_CHECK(!tf::test::parse_shard(wrong).has_value());
}
