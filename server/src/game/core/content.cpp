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

void merge_content(nlohmann::json& base, const nlohmann::json& extra) {
    for (const auto& [key, value] : extra.items()) {
        auto it = base.find(key);
        if (it == base.end()) base[key] = value;
        else if (it->is_array() && value.is_array()) it->insert(it->end(), value.begin(), value.end());
        else if (it->is_object() && value.is_object()) merge_content(*it, value);
    }
}

std::optional<nlohmann::json> ContentStore::load_merged(const std::string& relative_path) {
    auto data = load(relative_path);
    if (!data) return std::nullopt;
    const std::string folder = relative_path.substr(0, relative_path.rfind(".json"));
    for (const auto& file : list(folder)) {
        const auto extra = load(file);
        if (!extra) return std::nullopt;
        if (!extra->is_object()) {
            errors_.push_back("not a JSON object: " + file);
            return std::nullopt;
        }
        merge_content(*data, *extra);
    }
    return data;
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
