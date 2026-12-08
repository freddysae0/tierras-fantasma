// authserver: accounts, login and realm tickets over HTTPS + JSON
// (docs/sistemas/01-cuentas-y-acceso.md, 23-protocolo-de-red.md).
#include "auth/auth_server.hpp"
#include "auth/auth_service.hpp"
#include "common/app.hpp"
#include "common/db/open.hpp"
#include "common/log.hpp"
#include "common/shutdown.hpp"

#include <chrono>
#include <filesystem>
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
    const auto exe_dir = std::filesystem::absolute(std::filesystem::path(argv[0])).parent_path();

    auto db = tf::db::open_and_migrate("auth", config.get_string("Database.Auth", "auth.db"), exe_dir, config);
    if (!db) return 1;

    tf::auth::AuthSettings settings;
    settings.client_version = static_cast<std::uint32_t>(config.get_int("Auth.ClientVersion", 1));
    settings.session_idle_seconds = config.get_int("Auth.SessionIdleSeconds", 300);
    settings.ticket_seconds = config.get_int("Auth.TicketSeconds", 60);
    tf::auth::AuthService service(std::move(db), settings);

    tf::auth::ListenSettings listen;
    listen.bind_address = config.get_string("Auth.BindAddress", "127.0.0.1");
    listen.port = static_cast<int>(config.get_int("Auth.Port", 7400));
    listen.tls_cert_file = config.get_string("Auth.TlsCertFile", "");
    listen.tls_key_file = config.get_string("Auth.TlsKeyFile", "");
    listen.allow_plain_http = config.get_bool("Auth.AllowPlainHttp", false);

    tf::install_shutdown_handlers();
    tf::auth::AuthServer server(service);
    if (!server.start(listen)) return 1;
    tf::log::info("server.started", {{"version", TF_VERSION}, {"port", server.port()}, {"tls", server.tls()}});

    const auto start = std::chrono::steady_clock::now();
    while (!tf::shutdown_requested()) {
        if (options->run_seconds && std::chrono::steady_clock::now() - start >= std::chrono::seconds(*options->run_seconds)) break;
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
    }
    server.stop();
    tf::log::info("server.stopped", {{"reason", tf::shutdown_requested() ? "signal" : "run_seconds"}});
    return 0;
}
