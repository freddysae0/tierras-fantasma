#include "common/app.hpp"

#include "common/log.hpp"

#include <charconv>
#include <filesystem>
#include <iostream>
#include <string_view>
#include <vector>

namespace tf {

std::optional<AppOptions> parse_args(int argc, char** argv) {
    AppOptions options;
    for (int i = 1; i < argc; ++i) {
        const std::string_view arg = argv[i];
        if (arg == "--help" || arg == "-h") {
            options.show_help = true;
        } else if (arg == "--config" && i + 1 < argc) {
            options.config_path = argv[++i];
        } else if (arg == "--run-seconds" && i + 1 < argc) {
            const std::string_view value = argv[++i];
            int seconds = 0;
            const auto [ptr, ec] = std::from_chars(value.data(), value.data() + value.size(), seconds);
            if (ec != std::errc{} || ptr != value.data() + value.size() || seconds <= 0) {
                std::cerr << "--run-seconds needs a positive integer\n";
                return std::nullopt;
            }
            options.run_seconds = seconds;
        } else {
            std::cerr << "unknown argument: " << arg << "\n";
            return std::nullopt;
        }
    }
    return options;
}

bool load_config_and_logging(const std::string& service, const AppOptions& options, const char* argv0, Config& config) {
    namespace fs = std::filesystem;
    std::vector<fs::path> candidates;
    if (!options.config_path.empty()) {
        candidates.emplace_back(options.config_path);
    } else {
        const fs::path exe_dir = fs::absolute(fs::path(argv0)).parent_path();
        for (const auto& dir : {fs::current_path(), exe_dir}) {
            candidates.push_back(dir / (service + ".conf"));
            candidates.push_back(dir / (service + ".conf.dist"));
        }
    }

    std::string loaded;
    for (const auto& path : candidates) {
        if (fs::exists(path) && config.load_file(path.string())) {
            loaded = path.string();
            break;
        }
    }

    const auto level = log::parse_level(config.get_string("Log.Level", "info")).value_or(log::Level::info);
    log::init(service, level);

    if (loaded.empty()) {
        log::error("config.not_found", {{"service", service}});
        return false;
    }
    log::info("config.loaded", {{"path", loaded}});
    for (const auto& problem : config.errors()) log::warn("config.invalid_line", {{"detail", problem}});
    return true;
}

void print_usage(const std::string& service) {
    std::cout << "Usage: " << service << " [--config <file>] [--run-seconds <n>]\n"
              << "  --config <file>    config file (default: " << service << ".conf or " << service
              << ".conf.dist next to the executable)\n"
              << "  --run-seconds <n>  stop by itself after n seconds (useful for tests)\n";
}

}  // namespace tf
