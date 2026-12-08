// Game content as data (docs/sistemas/24-persistencia.md): the equivalent of
// the "world" database of the WoW emulators, but as JSON files in git under
// server/data/<system>/. Loaded once at startup, read-only afterwards.
//
// Each system parses its own files into typed stores in install():
//     auto items = world.content().load("s09_items/items.json");
//     if (!items) -> startup error
#pragma once

#include <nlohmann/json.hpp>

#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace tf {

class ContentStore {
public:
    explicit ContentStore(std::filesystem::path root) : root_(std::move(root)) {}

    const std::filesystem::path& root() const { return root_; }

    // Parses root/relative_path. nullopt (and an entry in errors()) if missing or invalid.
    std::optional<nlohmann::json> load(const std::string& relative_path);
    // Every *.json directly inside root/folder, sorted by name.
    std::vector<std::string> list(const std::string& folder) const;

    const std::vector<std::string>& errors() const { return errors_; }
    void add_error(std::string error) { errors_.push_back(std::move(error)); }

private:
    std::filesystem::path root_;
    std::vector<std::string> errors_;
};

}  // namespace tf
