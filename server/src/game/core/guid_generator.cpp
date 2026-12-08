#include "game/core/guid_generator.hpp"

#include "common/log.hpp"

#include <algorithm>
#include <cctype>

namespace tf {

namespace {

// Table and column names go into the SQL text (they cannot be parameters),
// so only plain identifiers are accepted.
bool is_identifier(const std::string& name) {
    if (name.empty() || std::isdigit(static_cast<unsigned char>(name[0]))) return false;
    return std::all_of(name.begin(), name.end(),
                       [](unsigned char c) { return std::isalnum(c) || c == '_'; });
}

}  // namespace

bool GuidGenerator::add_source(GuidType type, const std::string& table, const std::string& column) {
    if (!is_identifier(table) || !is_identifier(column)) {
        log::error("guid.invalid_source", {{"table", table}, {"column", column}});
        return false;
    }
    if (!db_) return false;
    try {
        auto max = db_->prepare("SELECT MAX(" + column + ") FROM " + table);
        std::uint64_t value = 0;
        if (max.step() && !max.column_is_null(0)) value = static_cast<std::uint64_t>(max.column_int(0));
        auto& highest = highest_[static_cast<std::uint8_t>(type)];
        highest = std::max(highest, value);
        log::debug("guid.source_added", {{"type", static_cast<std::int64_t>(type)},
                                         {"table", table},
                                         {"highest", static_cast<std::int64_t>(highest)}});
        return true;
    } catch (const db::DbError& e) {
        log::error("guid.source_failed", {{"table", table}, {"column", column}, {"error", e.what()}});
        return false;
    }
}

ObjectGuid GuidGenerator::next(GuidType type) {
    return ObjectGuid::make(type, ++highest_[static_cast<std::uint8_t>(type)]);
}

std::uint64_t GuidGenerator::highest(GuidType type) const {
    auto it = highest_.find(static_cast<std::uint8_t>(type));
    return it == highest_.end() ? 0 : it->second;
}

}  // namespace tf
