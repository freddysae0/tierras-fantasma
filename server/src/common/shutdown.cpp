#include "common/shutdown.hpp"

#include <atomic>
#include <csignal>

namespace tf {

namespace {

std::atomic<bool> g_shutdown{false};

extern "C" void on_signal(int) { g_shutdown.store(true); }

}  // namespace

void install_shutdown_handlers() {
    std::signal(SIGINT, on_signal);
    std::signal(SIGTERM, on_signal);
}

bool shutdown_requested() { return g_shutdown.load(); }

void request_shutdown() { g_shutdown.store(true); }

}  // namespace tf
