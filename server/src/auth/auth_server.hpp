// Runs an AuthService on an HTTPS listener (or plain HTTP on loopback for
// local development and the tests: Auth.AllowPlainHttp = 1).
#pragma once

#include "auth/auth_service.hpp"

#include <memory>
#include <string>
#include <thread>

namespace httplib {
class Server;
}

namespace tf::auth {

struct ListenSettings {
    std::string bind_address = "127.0.0.1";
    int port = 7400;  // 0 = any free port
    std::string tls_cert_file;  // PEM; empty = plain HTTP (only if allow_plain_http)
    std::string tls_key_file;
    bool allow_plain_http = false;
};

class AuthServer {
public:
    explicit AuthServer(AuthService& service);
    ~AuthServer();

    // Binds and starts serving on a background thread. Returns false (and logs
    // why) if TLS is required but not configured, or the port is busy.
    bool start(const ListenSettings& settings);
    void stop();
    int port() const { return port_; }
    bool tls() const { return tls_; }

private:
    AuthService& service_;
    std::unique_ptr<httplib::Server> server_;
    std::thread thread_;
    int port_ = 0;
    bool tls_ = false;
};

}  // namespace tf::auth
