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

// Adds `extra` to `base`: lists are appended and objects joined key by key
// (a repeated value keeps the first one). Repeated ids are not checked here:
// each system rejects them when it validates its rows.
void merge_content(nlohmann::json& base, const nlohmann::json& extra);

class ContentStore {
public:
    explicit ContentStore(std::filesystem::path root) : root_(std::move(root)) {}

    const std::filesystem::path& root() const { return root_; }

    // Parses root/relative_path. nullopt (and an entry in errors()) if missing or invalid.
    std::optional<nlohmann::json> load(const std::string& relative_path);
    // load() plus every root/<path without .json>/*.json, joined with merge_content():
    // "s09_items/items.json" also reads s09_items/items/*.json. So a zone or a
    // class can have its own file. The base file must exist; the folder may not.
    std::optional<nlohmann::json> load_merged(const std::string& relative_path);
    // Every *.json directly inside root/folder, sorted by name.
    std::vector<std::string> list(const std::string& folder) const;

    const std::vector<std::string>& errors() const { return errors_; }
    void add_error(std::string error) { errors_.push_back(std::move(error)); }

private:
    std::filesystem::path root_;
    std::vector<std::string> errors_;
};

}  // namespace tf
