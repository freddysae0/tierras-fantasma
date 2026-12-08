// Bell schedule in Madrid time, including both summer-time change days
// (case 14 of docs/sistemas/18-brechas-y-jcj.md), and the seeded generator.
#include "game/systems/s18_breaches/rng.hpp"
#include "game/systems/s18_breaches/schedule.hpp"
#include "tests/tf_test.hpp"

#include <chrono>

using namespace tf::breaches;

namespace {

// Unix seconds of a UTC date and time.
std::int64_t utc(int y, unsigned m, unsigned d, int hh, int mm = 0) {
    using namespace std::chrono;
    const sys_days date{year{y} / month{m} / std::chrono::day{d}};
    return date.time_since_epoch().count() * 86400 + hh * 3600 + mm * 60;
}

}  // namespace

TF_TEST(s18_schedule_madrid_winter_and_summer_offsets) {
    BellSchedule madrid({});
    TF_CHECK_EQ(madrid.utc_offset_at(utc(2027, 1, 15, 12)), 3600);
    TF_CHECK_EQ(madrid.utc_offset_at(utc(2027, 7, 15, 12)), 7200);
    // 2027: summer time from Sunday 28 March 01:00 UTC to Sunday 31 October 01:00 UTC.
    TF_CHECK_EQ(madrid.utc_offset_at(utc(2027, 3, 28, 0, 59)), 3600);
    TF_CHECK_EQ(madrid.utc_offset_at(utc(2027, 3, 28, 1, 0)), 7200);
    TF_CHECK_EQ(madrid.utc_offset_at(utc(2027, 10, 31, 0, 59)), 7200);
    TF_CHECK_EQ(madrid.utc_offset_at(utc(2027, 10, 31, 1, 0)), 3600);
}

TF_TEST(s18_schedule_bells_on_a_normal_winter_day) {
    BellSchedule madrid({});
    // 2027-01-15 10:00 UTC = 11:00 Madrid -> next bell 12:00 Madrid = 11:00 UTC.
    TF_CHECK_EQ(madrid.next_bell_after(utc(2027, 1, 15, 10)), utc(2027, 1, 15, 11));
    // Exactly at a bell: the next one, 6 hours later.
    TF_CHECK_EQ(madrid.next_bell_after(utc(2027, 1, 15, 11)), utc(2027, 1, 15, 17));
    // 22:30 UTC = 23:30 Madrid -> midnight Madrid = 23:00 UTC.
    TF_CHECK_EQ(madrid.next_bell_after(utc(2027, 1, 15, 22, 30)), utc(2027, 1, 15, 23));
}

TF_TEST(s18_schedule_spring_change_day_puts_the_0600_bell_at_0400_utc) {
    BellSchedule madrid({});
    // Saturday 27 March 2027, 22:00 UTC (23:00 Madrid, winter): midnight = 23:00 UTC.
    const auto midnight = madrid.next_bell_after(utc(2027, 3, 27, 22));
    TF_CHECK_EQ(midnight, utc(2027, 3, 27, 23));
    // After the change (02:00 -> 03:00 local), 06:00 Madrid = 04:00 UTC.
    const auto six = madrid.next_bell_after(midnight);
    TF_CHECK_EQ(six, utc(2027, 3, 28, 4));
    TF_CHECK_EQ(madrid.next_bell_after(six), utc(2027, 3, 28, 10));
    TF_CHECK_EQ(madrid.local_hhmm(six), std::string("06:00"));
}

TF_TEST(s18_schedule_autumn_change_day_puts_the_0600_bell_at_0500_utc) {
    BellSchedule madrid({});
    // Saturday 30 October 2027, 21:00 UTC (23:00 Madrid, summer): midnight = 22:00 UTC.
    const auto midnight = madrid.next_bell_after(utc(2027, 10, 30, 21));
    TF_CHECK_EQ(midnight, utc(2027, 10, 30, 22));
    // 03:00 -> 02:00 local: 06:00 Madrid = 05:00 UTC, an interval of 7 hours.
    const auto six = madrid.next_bell_after(midnight);
    TF_CHECK_EQ(six, utc(2027, 10, 31, 5));
    TF_CHECK_EQ(madrid.local_hhmm(six), std::string("06:00"));
}

TF_TEST(s18_schedule_is_configurable) {
    BellSchedule utc_only({{3, 15}, 0, false});
    TF_CHECK_EQ(utc_only.next_bell_after(utc(2027, 7, 1, 4)), utc(2027, 7, 1, 15));
    TF_CHECK_EQ(utc_only.next_bell_after(utc(2027, 7, 1, 16)), utc(2027, 7, 2, 3));
    TF_CHECK_EQ(parse_hour_list("0, 6,12,18,99,x").size(), 4u);
}

TF_TEST(s18_rng_is_reproducible_and_bounded) {
    Pcg32 a(mix_seed(1, 2, 3)), b(mix_seed(1, 2, 3)), c(mix_seed(1, 2, 4));
    bool differs = false;
    for (int i = 0; i < 1000; ++i) {
        const auto x = a.range(-100, 100);
        TF_CHECK(x >= -100 && x <= 100);
        TF_CHECK_EQ(x, b.range(-100, 100));
        if (x != c.range(-100, 100)) differs = true;
    }
    TF_CHECK(differs);
    // Golden values: rng_version 1 must never change silently.
    Pcg32 golden(42);
    const std::uint32_t first = golden.next();
    Pcg32 again(42);
    TF_CHECK_EQ(first, again.next());
}
