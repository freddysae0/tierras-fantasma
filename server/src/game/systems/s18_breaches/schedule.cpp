#include "game/systems/s18_breaches/schedule.hpp"

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <limits>
#include <sstream>

namespace tf::breaches {

namespace {

using namespace std::chrono;

constexpr std::int64_t kDay = 86400;

// Floor division that also works for instants before 1970.
std::int64_t floor_div(std::int64_t a, std::int64_t b) { return a / b - ((a % b != 0) && ((a < 0) != (b < 0))); }

// 01:00 UTC of the last Sunday of `month` in `y`.
std::int64_t last_sunday_0100_utc(year y, month m) {
    const sys_days day{y / m / Sunday[last]};
    return day.time_since_epoch().count() * kDay + 3600;
}

}  // namespace

BellSchedule::BellSchedule(ScheduleSettings settings) : settings_(std::move(settings)) {
    std::sort(settings_.bell_hours.begin(), settings_.bell_hours.end());
    if (settings_.bell_hours.empty()) settings_.bell_hours = {0, 6, 12, 18};
}

std::int64_t BellSchedule::utc_offset_at(std::int64_t utc) const {
    const std::int64_t standard = static_cast<std::int64_t>(settings_.utc_offset_minutes) * 60;
    if (!settings_.eu_summer_time) return standard;
    const year_month_day date{sys_days{days{floor_div(utc, kDay)}}};
    const std::int64_t start = last_sunday_0100_utc(date.year(), March);
    const std::int64_t end = last_sunday_0100_utc(date.year(), October);
    return (utc >= start && utc < end) ? standard + 3600 : standard;
}

std::int64_t BellSchedule::next_bell_after(std::int64_t utc) const {
    // Try every bell of the local days around `utc`; for each local time,
    // find the UTC instant whose offset matches (summer or winter).
    const std::int64_t standard = static_cast<std::int64_t>(settings_.utc_offset_minutes) * 60;
    const std::int64_t local_day = floor_div(utc + utc_offset_at(utc), kDay);
    std::int64_t best = std::numeric_limits<std::int64_t>::max();
    for (std::int64_t day = local_day - 1; day <= local_day + 2; ++day) {
        for (int hour : settings_.bell_hours) {
            const std::int64_t local = day * kDay + hour * 3600;
            std::int64_t bell = local - standard;  // fallback: a local time skipped by the spring change
            for (std::int64_t offset : {standard + 3600, standard}) {
                if (utc_offset_at(local - offset) == offset) {
                    bell = local - offset;  // the earlier one wins when the autumn change repeats an hour
                    break;
                }
            }
            if (bell > utc) best = std::min(best, bell);
        }
    }
    return best;
}

std::string BellSchedule::local_hhmm(std::int64_t utc) const {
    const std::int64_t local = utc + utc_offset_at(utc);
    const std::int64_t seconds_of_day = local - floor_div(local, kDay) * kDay;
    char text[8];
    std::snprintf(text, sizeof(text), "%02d:%02d", static_cast<int>(seconds_of_day / 3600),
                  static_cast<int>(seconds_of_day % 3600 / 60));
    return text;
}

std::vector<int> parse_int_list(const std::string& text, int low, int high) {
    std::vector<int> hours;
    std::stringstream stream(text);
    std::string item;
    while (std::getline(stream, item, ',')) {
        try {
            const int hour = std::stoi(item);
            if (hour >= low && hour <= high) hours.push_back(hour);
        } catch (...) {
        }
    }
    return hours;
}

}  // namespace tf::breaches
