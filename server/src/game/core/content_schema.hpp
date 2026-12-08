// Validating content files at startup (docs/sistemas/24-persistencia.md, R22).
//
// Content is a JSON array of records (one per item, creature, recipe...).
// Each system lists the fields it needs and checks the file in install():
//
//     static const std::vector<FieldRule> rules = {
//         {"id", FieldType::unsigned_integer},
//         {"name", FieldType::string},
//         {"stack", FieldType::unsigned_integer, /*required=*/false},
//     };
//     auto items = world.content().load("s09_items/items.json");
//     if (!items || !check_records(world.content(), *items, rules, "s09_items/items.json")) return false;
//
// Errors go to ContentStore::errors(), which aborts startup after install
// with one log line per problem, so a bad file never reaches players.
#pragma once

#include "game/core/content.hpp"

#include <nlohmann/json.hpp>

#include <string>
#include <vector>

namespace tf {

enum class FieldType { any, integer, unsigned_integer, number, string, boolean, array, object };

struct FieldRule {
    std::string name;
    FieldType type = FieldType::any;
    bool required = true;
};

// Checks that `records` is an array of objects with the fields of `rules`
// and, if `unique_key` is not empty, that its value is never repeated.
// Returns one human-readable error per problem ("file[3] (id 7): ...").
std::vector<std::string> validate_records(const nlohmann::json& records, const std::vector<FieldRule>& rules,
                                          const std::string& context, const std::string& unique_key = "id");

// validate_records + adds the errors to `content`. True when there were none.
bool check_records(ContentStore& content, const nlohmann::json& records, const std::vector<FieldRule>& rules,
                   const std::string& context, const std::string& unique_key = "id");

}  // namespace tf
