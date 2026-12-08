// A fresh temporary folder for a test, unique to this test process: several
// test runs (other worktrees, other agents) may run at the same time and must
// never share or delete each other's files.
#pragma once

#include <chrono>
#include <filesystem>
#include <random>
#include <string>

namespace tf::test {

inline std::filesystem::path temp_dir(const std::string& name) {
    static const std::string run_id = [] {
        std::random_device rd;
        return std::to_string(rd()) + "_" +
               std::to_string(std::chrono::steady_clock::now().time_since_epoch().count() % 1000000);
    }();
    auto dir = std::filesystem::temp_directory_path() / "tf_tests" / run_id / name;
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
    std::filesystem::create_directories(dir);
    return dir;
}

}  // namespace tf::test
