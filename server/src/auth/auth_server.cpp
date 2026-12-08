#include "auth/auth_server.hpp"

#include "common/log.hpp"
#include "common/tls_init.hpp"

#include <httplib.h>

namespace tf::auth {

AuthServer::AuthServer(AuthService& service) : service_(service) {}

AuthServer::~AuthServer() { stop(); }

bool AuthServer::start(const ListenSettings& settings) {
    crypto::init_mbedtls();
    if (!settings.tls_cert_file.empty()) {
        auto ssl = std::make_unique<httplib::SSLServer>(settings.tls_cert_file.c_str(), settings.tls_key_file.c_str());
        if (!ssl->is_valid()) {
            log::error("auth.tls_invalid", {{"cert", settings.tls_cert_file}});
            return false;
        }
        server_ = std::move(ssl);
        tls_ = true;
    } else if (settings.allow_plain_http) {
        // Plain HTTP only for development on this machine: passwords would
        // travel in clear text over a real network.
        if (settings.bind_address != "127.0.0.1" && settings.bind_address != "localhost") {
            log::error("auth.plain_http_refused", {{"bind", settings.bind_address}});
            return false;
        }
        server_ = std::make_unique<httplib::Server>();
        tls_ = false;
    } else {
        log::error("auth.tls_required", {{"hint", "set Auth.TlsCertFile/Auth.TlsKeyFile, or Auth.AllowPlainHttp = 1 on 127.0.0.1"}});
        return false;
    }

    server_->set_payload_max_length(16 * 1024);
    server_->set_read_timeout(5, 0);
    service_.register_routes(*server_);

    if (settings.port == 0) {
        port_ = server_->bind_to_any_port(settings.bind_address);
    } else {
        port_ = server_->bind_to_port(settings.bind_address, settings.port) ? settings.port : -1;
    }
    if (port_ <= 0) {
        log::error("auth.bind_failed", {{"bind", settings.bind_address}, {"port", settings.port}});
        return false;
    }
    thread_ = std::thread([this] { server_->listen_after_bind(); });
    log::info("auth.listening", {{"bind", settings.bind_address}, {"port", port_}, {"tls", tls_}});
    return true;
}

void AuthServer::stop() {
    if (server_) server_->stop();
    if (thread_.joinable()) thread_.join();
}

}  // namespace tf::auth
