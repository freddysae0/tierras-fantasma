#include "game/core/content.hpp"

#include <algorithm>
#include <fstream>

namespace tf {

std::optional<nlohmann::json> ContentStore::load(const std::string& relative_path) {
    const auto path = root_ / relative_path;
    std::ifstream in(path, std::ios::binary);
    if (!in) {
        errors_.push_back("content file not found: " + path.string());
        return std::nullopt;
    }
    try {
        return nlohmann::json::parse(in, nullptr, true, /*ignore_comments=*/true);
    } catch (const std::exception& e) {
        errors_.push_back("invalid JSON in " + path.string() + ": " + e.what());
        return std::nullopt;
    }
}

std::vector<std::string> ContentStore::list(const std::string& folder) const {
    std::vector<std::string> files;
    std::error_code ec;
    for (const auto& entry : std::filesystem::directory_iterator(root_ / folder, ec)) {
        if (entry.is_regular_file() && entry.path().extension() == ".json") {
            files.push_back((std::filesystem::path(folder) / entry.path().filename()).generic_string());
        }
    }
    std::sort(files.begin(), files.end());
    return files;
}

}  // namespace tf
