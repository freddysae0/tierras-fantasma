// worldserver: the realm. Characters and the whole game, over ENet.
#include "common/app.hpp"
#include "common/db/db_worker.hpp"
#include "common/db/open.hpp"
#include "common/log.hpp"
#include "common/net/enet_transport.hpp"
#include "common/shutdown.hpp"
#include "game/core/console_input.hpp"
#include "game/systems_registry.hpp"
#include "game/world.hpp"

#include <chrono>
#include <filesystem>

namespace {

// The worldserver announces itself in auth.realmlist (like TrinityCore marking
// its realm online), so the authserver can list it and hand out tickets.
void announce_realm(tf::db::Database& auth, const tf::Config& config, std::uint32_t realm_id, bool online) {
    auth.prepare(
            "INSERT INTO realmlist (id, name, address, port, online) VALUES (?1, ?2, ?3, ?4, ?5)"
            " ON CONFLICT(id) DO UPDATE SET name = ?2, address = ?3, port = ?4, online = ?5")
        .bind(1, realm_id)
        .bind(2, config.get_string("Realm.Name", "Brumaria"))
        .bind(3, config.get_string("Realm.PublicAddress", "127.0.0.1"))
        .bind(4, config.get_int("World.Port", 7401))
        .bind(5, online ? 1 : 0)
        .run();
}

}  // namespace

int main(int argc, char** argv) {
    const auto options = tf::parse_args(argc, argv);
    if (!options) return 2;
    if (options->show_help) {
        tf::print_usage("worldserver");
        return 0;
    }

    tf::Config config;
    if (!tf::load_config_and_logging("worldserver", *options, argv[0], config)) return 1;
    const auto exe_dir = std::filesystem::absolute(std::filesystem::path(argv[0])).parent_path();

    tf::WorldSettings settings;
    settings.tick = std::chrono::milliseconds(config.get_int("World.TickMs", 50));
    settings.summary_interval = std::chrono::seconds(config.get_int("World.SummaryIntervalSeconds", 10));
    settings.max_packets_per_update = static_cast<std::size_t>(config.get_int("Session.MaxPacketsPerUpdate", 100));
    settings.realm_id = static_cast<std::uint32_t>(config.get_int("Realm.Id", 1));
    settings.client_version = static_cast<std::uint32_t>(config.get_int("World.ClientVersion", tf::kProtocolVersion));
    if (settings.tick.count() <= 0 || settings.summary_interval.count() <= 0 || settings.max_packets_per_update == 0) {
        tf::log::error("config.invalid", {{"detail", "World.TickMs, World.SummaryIntervalSeconds and "
                                                     "Session.MaxPacketsPerUpdate must be positive"}});
        return 1;
    }

    auto auth = tf::db::open_and_migrate("auth", config.get_string("Database.Auth", "auth.db"), exe_dir, config);
    auto characters =
        tf::db::open_and_migrate("characters", config.get_string("Database.Characters", "characters.db"), exe_dir, config);
    if (!auth || !characters) return 1;
    announce_realm(*auth, config, settings.realm_id, true);

    tf::db::DbWorker auth_db(std::move(auth), tf::db::DbWorker::Mode::threaded);
    tf::db::DbWorker characters_db(std::move(characters), tf::db::DbWorker::Mode::threaded);
    tf::ContentStore content(config.get_string("World.DataDir", TF_DATA_DIR));

    tf::net::EnetServer network;
    const auto bind = config.get_string("World.BindAddress", "127.0.0.1");
    const auto port = static_cast<std::uint16_t>(config.get_int("World.Port", 7401));
    if (!network.start(bind, port, static_cast<std::size_t>(config.get_int("World.MaxConnections", 1000)))) {
        tf::log::error("net.bind_failed", {{"bind", bind}, {"port", static_cast<std::int64_t>(port)}});
        return 1;
    }

    tf::World world(settings, {&config, &auth_db, &characters_db, &content, &network});
    if (!world.install_systems(tf::make_all_systems())) return 1;

    tf::install_shutdown_handlers();
    // Server console (19 R11): typed lines run as GM commands on the next tick.
    if (config.get_bool("Console.Enabled", true)) tf::console_input().start_stdin_reader();
    tf::log::info("server.started", {{"version", TF_VERSION},
                                     {"realm", config.get_string("Realm.Name", "Brumaria")},
                                     {"port", static_cast<std::int64_t>(network.port())},
                                     {"tick_ms", static_cast<std::int64_t>(settings.tick.count())}});

    std::optional<std::chrono::seconds> run_for;
    if (options->run_seconds) run_for = std::chrono::seconds(*options->run_seconds);
    world.run(run_for);

    auth_db.drain();
    announce_realm(auth_db.startup_connection(), config, settings.realm_id, false);
    tf::log::info("server.stopped", {{"reason", tf::shutdown_requested() ? "signal" : "run_seconds"}});
    return 0;
}
