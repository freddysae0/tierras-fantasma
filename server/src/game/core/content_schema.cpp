#include "game/core/content_schema.hpp"

#include <set>

namespace tf {

namespace {

const char* type_name(FieldType type) {
    switch (type) {
        case FieldType::any: return "any";
        case FieldType::integer: return "integer";
        case FieldType::unsigned_integer: return "unsigned integer";
        case FieldType::number: return "number";
        case FieldType::string: return "string";
        case FieldType::boolean: return "boolean";
        case FieldType::array: return "array";
        case FieldType::object: return "object";
    }
    return "?";
}

bool has_type(const nlohmann::json& value, FieldType type) {
    switch (type) {
        case FieldType::any: return true;
        case FieldType::integer: return value.is_number_integer();
        // nlohmann stores non-negative literals as unsigned.
        case FieldType::unsigned_integer: return value.is_number_unsigned();
        case FieldType::number: return value.is_number();
        case FieldType::string: return value.is_string();
        case FieldType::boolean: return value.is_boolean();
        case FieldType::array: return value.is_array();
        case FieldType::object: return value.is_object();
    }
    return false;
}

}  // namespace

std::vector<std::string> validate_records(const nlohmann::json& records, const std::vector<FieldRule>& rules,
                                          const std::string& context, const std::string& unique_key) {
    std::vector<std::string> errors;
    if (!records.is_array()) {
        errors.push_back(context + ": must be an array of records");
        return errors;
    }
    std::set<std::string> seen_keys;
    for (std::size_t i = 0; i < records.size(); ++i) {
        const auto& record = records[i];
        std::string where = context + "[" + std::to_string(i) + "]";
        if (!record.is_object()) {
            errors.push_back(where + ": must be an object");
            continue;
        }
        if (!unique_key.empty() && record.contains(unique_key)) {
            const auto key = record[unique_key].is_string() ? record[unique_key].get<std::string>()
                                                            : record[unique_key].dump();
            where += " (" + unique_key + " " + key + ")";
            if (!seen_keys.insert(key).second) errors.push_back(where + ": duplicate " + unique_key);
        }
        for (const auto& rule : rules) {
            auto it = record.find(rule.name);
            if (it == record.end()) {
                if (rule.required) errors.push_back(where + ": missing field '" + rule.name + "'");
                continue;
            }
            if (!has_type(*it, rule.type)) {
                errors.push_back(where + ": field '" + rule.name + "' must be " + type_name(rule.type));
            }
        }
    }
    return errors;
}

bool check_records(ContentStore& content, const nlohmann::json& records, const std::vector<FieldRule>& rules,
                   const std::string& context, const std::string& unique_key) {
    auto errors = validate_records(records, rules, context, unique_key);
    for (auto& error : errors) content.add_error(std::move(error));
    return errors.empty();
}

}  // namespace tf
