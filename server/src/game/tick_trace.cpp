#include "game/tick_trace.hpp"

namespace tf {

bool TickTrace::open(const std::string& path) {
    file_.open(path, std::ios::trunc);
    if (!file_) return false;
    file_ << "at_us,work_us,poll_us,sessions_us,systems_us,db_us,flush_us,players\n" << std::flush;
    return true;
}

void TickTrace::write(std::int64_t at_us, std::int64_t work_us, const TickParts& parts, std::size_t players) {
    if (!enabled()) return;
    file_ << at_us << ',' << work_us << ',' << parts.poll << ',' << parts.sessions << ',' << parts.systems << ',' << parts.db << ','
          << parts.flush << ',' << players << '\n' << std::flush;  // the reader follows the file
}

}  // namespace tf
