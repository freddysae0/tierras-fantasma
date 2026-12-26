// One CSV line per tick with how long each part took, for the load test
// (docs/arquitectura/prueba-de-carga.md). Percentiles need every tick: the
// average and the maximum of world.tick_summary do not show them.
// Off unless World.TickTraceFile names a file.
#pragma once

#include <cstdint>
#include <fstream>
#include <string>

namespace tf {

// Microseconds of each part of World::update, in order.
struct TickParts {
    std::int64_t poll = 0;      // receive, decrypt and queue
    std::int64_t sessions = 0;  // packet handlers
    std::int64_t systems = 0;   // System::update of all of them
    std::int64_t db = 0;        // database callbacks
    std::int64_t flush = 0;     // encrypt and send
};

class TickTrace {
public:
    bool open(const std::string& path);
    bool enabled() const { return file_.is_open(); }
    // at_us: when the tick started (unix time, to match it with other logs).
    void write(std::int64_t at_us, std::int64_t work_us, const TickParts& parts, std::size_t players);

private:
    std::ofstream file_;
};

}  // namespace tf
