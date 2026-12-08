// Configuration files in the style of the WoW emulators:
//   # comment
//   Key.Name = value   # trailing comment
#pragma once

#include <cstdint>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

namespace tf {

class Config {
public:
    // Reads a file. Returns false if it cannot be opened (problems inside the
    // file are collected in errors(), they do not stop the load).
    bool load_file(const std::string& path);
    void parse(std::string_view text);

    std::string get_string(const std::string& key, const std::string& fallback) const;
    std::int64_t get_int(const std::string& key, std::int64_t fallback) const;
    bool get_bool(const std::string& key, bool fallback) const;

    bool has(const std::string& key) const { return values_.contains(key); }
    const std::vector<std::string>& errors() const { return errors_; }

private:
    std::unordered_map<std::string, std::string> values_;
    mutable std::vector<std::string> errors_;
};

}  // namespace tf
