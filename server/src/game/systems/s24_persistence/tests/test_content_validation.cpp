// Content validation at startup (docs/sistemas/24-persistencia.md, R22).
#include "game/core/content_schema.hpp"
#include "tests/tf_test.hpp"

#include <algorithm>

using namespace tf;
using nlohmann::json;

namespace {

const std::vector<FieldRule> kItemRules = {
    {"id", FieldType::unsigned_integer},
    {"name", FieldType::string},
    {"quality", FieldType::unsigned_integer},
    {"stackable", FieldType::boolean, /*required=*/false},
};

bool mentions(const std::vector<std::string>& errors, const std::string& text) {
    return std::any_of(errors.begin(), errors.end(), [&](const std::string& e) { return e.find(text) != std::string::npos; });
}

}  // namespace

TF_TEST(content_validation_accepts_a_valid_file) {
    const auto records = json::parse(R"([
        {"id": 1, "name": "Espada corta", "quality": 1},
        {"id": 2, "name": "Escudo", "quality": 2, "stackable": false}
    ])");
    TF_CHECK(validate_records(records, kItemRules, "s09_items/items.json").empty());
}

TF_TEST(content_validation_reports_missing_fields_wrong_types_and_duplicates) {
    const auto records = json::parse(R"([
        {"id": 1, "name": "Espada corta"},
        {"id": 2, "name": 7, "quality": 1},
        {"id": 2, "name": "Repetida", "quality": -1},
        "not an object"
    ])");
    const auto errors = validate_records(records, kItemRules, "items.json");
    TF_CHECK(mentions(errors, "items.json[0] (id 1): missing field 'quality'"));
    TF_CHECK(mentions(errors, "items.json[1] (id 2): field 'name' must be string"));
    TF_CHECK(mentions(errors, "items.json[2] (id 2): duplicate id"));
    TF_CHECK(mentions(errors, "items.json[2] (id 2): field 'quality' must be unsigned integer"));
    TF_CHECK(mentions(errors, "items.json[3]: must be an object"));
}

TF_TEST(content_validation_requires_an_array) {
    const auto errors = validate_records(json::object(), kItemRules, "items.json");
    TF_CHECK_EQ(errors.size(), 1u);
    TF_CHECK(mentions(errors, "must be an array"));
}

TF_TEST(content_validation_errors_go_to_the_content_store_and_abort_startup) {
    ContentStore content(".");
    TF_CHECK(check_records(content, json::parse(R"([{"id": 1, "name": "a", "quality": 0}])"), kItemRules, "ok.json"));
    TF_CHECK(content.errors().empty());
    TF_CHECK(!check_records(content, json::parse(R"([{"id": 1}])"), kItemRules, "bad.json"));
    TF_CHECK_EQ(content.errors().size(), 2u);  // name and quality
}
