// Startup shared by authserver and worldserver: command line, config file and logging.
#pragma once

#include "common/config.hpp"

#include <optional>
#include <string>

namespace tf {

struct AppOptions {
    std::string config_path;            // --config <path>; empty = look next to the executable
    std::optional<int> run_seconds;     // --run-seconds <n>; stop by itself after n seconds
    bool show_help = false;
};

// Returns std::nullopt (and prints why) if the arguments are invalid.
std::optional<AppOptions> parse_args(int argc, char** argv);

// Loads <name>.conf, or <name>.conf.dist if there is no local copy, from the
// working directory or next to the executable. Initialises logging with the
// service name and Log.Level. Returns false if no config file could be read.
bool load_config_and_logging(const std::string& service, const AppOptions& options, const char* argv0, Config& config);

void print_usage(const std::string& service);

}  // namespace tf
