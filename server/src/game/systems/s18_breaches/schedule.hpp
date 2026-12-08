// When the battle bell rings (docs/sistemas/18-brechas-y-jcj.md, R1-R3).
//
// Bells are local hours (00:00, 06:00, 12:00 and 18:00 in Madrid by default).
// The time zone is NOT read from the OS time zone database: we write the EU
// rule by hand so every machine computes the same instant:
//   - standard offset: UtcOffsetMinutes (Madrid: +60)
//   - summer time (+60 more) from the last Sunday of March at 01:00 UTC
//     until the last Sunday of October at 01:00 UTC (EU directive 2000/84/EC).
// All instants are Unix seconds in UTC.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace tf::breaches {

struct ScheduleSettings {
    std::vector<int> bell_hours{0, 6, 12, 18};  // local hours, 0-23
    int utc_offset_minutes = 60;                 // standard time (winter)
    bool eu_summer_time = true;
};

class BellSchedule {
public:
    explicit BellSchedule(ScheduleSettings settings);

    // Offset of local time from UTC at this instant, in seconds.
    std::int64_t utc_offset_at(std::int64_t utc) const;
    // The first bell strictly after `utc`.
    std::int64_t next_bell_after(std::int64_t utc) const;
    // Local "HH:MM" of an instant (for the chronicle).
    std::string local_hhmm(std::int64_t utc) const;

    const ScheduleSettings& settings() const { return settings_; }

private:
    ScheduleSettings settings_;
};

// Parses "0,6,12,18" into integers in [low, high]; ignores invalid entries.
std::vector<int> parse_int_list(const std::string& text, int low, int high);
inline std::vector<int> parse_hour_list(const std::string& text) { return parse_int_list(text, 0, 23); }

}  // namespace tf::breaches
