// Temporary folders for the tests of system 24, unique per process (several
// builds may run tf_tests at the same time).
#pragma once

#include <filesystem>
#include <random>
#include <string>

namespace tf::test::s24 {

inline const std::filesystem::path& process_temp_root() {
    static const std::filesystem::path root = [] {
        std::random_device device;
        const auto suffix = std::to_string(device()) + "_" + std::to_string(device());
        return std::filesystem::temp_directory_path() / "tf_tests" / ("s24_" + suffix);
    }();
    return root;
}

// An empty folder for one test.
inline std::filesystem::path fresh_folder(const std::string& name) {
    const auto dir = process_temp_root() / name;
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    return dir;
}

}  // namespace tf::test::s24
