// worldserver: the realm. Characters and the whole game.
#include "common/app.hpp"
#include "common/log.hpp"
#include "common/shutdown.hpp"
#include "worldserver/world.hpp"

#include <chrono>

int main(int argc, char** argv) {
    const auto options = tf::parse_args(argc, argv);
    if (!options) return 2;
    if (options->show_help) {
        tf::print_usage("worldserver");
        return 0;
    }

    tf::Config config;
    if (!tf::load_config_and_logging("worldserver", *options, argv[0], config)) return 1;

    tf::WorldSettings settings;
    settings.tick = std::chrono::milliseconds(config.get_int("World.TickMs", 50));
    settings.summary_interval = std::chrono::seconds(config.get_int("World.SummaryIntervalSeconds", 10));
    settings.max_packets_per_update = static_cast<std::size_t>(config.get_int("Session.MaxPacketsPerUpdate", 100));
    if (settings.tick.count() <= 0 || settings.summary_interval.count() <= 0 || settings.max_packets_per_update == 0) {
        tf::log::error("config.invalid", {{"detail", "World.TickMs, World.SummaryIntervalSeconds and "
                                                     "Session.MaxPacketsPerUpdate must be positive"}});
        return 1;
    }

    tf::install_shutdown_handlers();
    tf::log::info("server.started", {{"version", TF_VERSION},
                                     {"realm", config.get_string("Realm.Name", "Brumaria")},
                                     {"tick_ms", static_cast<std::int64_t>(settings.tick.count())}});

    tf::World world(settings);
    std::optional<std::chrono::seconds> run_for;
    if (options->run_seconds) run_for = std::chrono::seconds(*options->run_seconds);
    world.run(run_for);

    tf::log::info("server.stopped", {{"reason", tf::shutdown_requested() ? "signal" : "run_seconds"}});
    return 0;
}
