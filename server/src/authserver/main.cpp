// authserver: registration, login, sessions and the realm list.
// This first version only starts, loads its config and waits; accounts come
// with the spec in docs/sistemas/01-cuentas-y-acceso.md.
#include "common/app.hpp"
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "common/shutdown.hpp"

#include <chrono>
#include <thread>

int main(int argc, char** argv) {
    const auto options = tf::parse_args(argc, argv);
    if (!options) return 2;
    if (options->show_help) {
        tf::print_usage("authserver");
        return 0;
    }

    tf::Config config;
    if (!tf::load_config_and_logging("authserver", *options, argv[0], config)) return 1;

    const auto summary_interval = std::chrono::seconds(config.get_int("Auth.SummaryIntervalSeconds", 30));
    if (summary_interval.count() <= 0) {
        tf::log::error("config.invalid", {{"detail", "Auth.SummaryIntervalSeconds must be positive"}});
        return 1;
    }

    tf::install_shutdown_handlers();
    tf::log::info("server.started", {{"version", TF_VERSION}});

    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    auto last_summary = start;
    while (!tf::shutdown_requested()) {
        const auto now = Clock::now();
        if (options->run_seconds && now - start >= std::chrono::seconds(*options->run_seconds)) break;
        if (now - last_summary >= summary_interval) {
            tf::log::info("auth.summary", {{"uptime_s", static_cast<std::int64_t>(
                                                            std::chrono::duration_cast<std::chrono::seconds>(now - start)
                                                                .count())}});
            last_summary = now;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }

    tf::log::info("server.stopped", {{"reason", tf::shutdown_requested() ? "signal" : "run_seconds"}});
    return 0;
}
