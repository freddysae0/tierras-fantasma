// Name rules of docs/sistemas/02-personajes.md (R8-R12) and the "Límites" cases.
#include "game/systems/s02_characters/names.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using tf::characters::check_name;
using tf::characters::name_key;
using tf::characters::NameFilter;

namespace {

NameFilter test_filter() {
    NameFilter filter;
    filter.reserved = {"admin", "gm"};
    filter.words = {{"mierda", true}, {"tonto", false}};
    return filter;
}

CharCreateResult result_of(std::string_view name) { return check_name(name, test_filter()).result; }

}  // namespace

TF_TEST(s02_names_length_limits) {
    TF_CHECK(result_of("A") == CharCreateResult::CHAR_NAME_INVALID_LENGTH);
    TF_CHECK(result_of("Abcdefghijklm") == CharCreateResult::CHAR_NAME_INVALID_LENGTH);  // 13
    TF_CHECK(result_of("Ab") == CharCreateResult::CHAR_CREATE_SUCCESS);
    TF_CHECK(result_of("Abcdefghijkl") == CharCreateResult::CHAR_CREATE_SUCCESS);  // 12
    TF_CHECK(result_of("Ñañañañañaña") == CharCreateResult::CHAR_CREATE_SUCCESS);  // 12 letters, 18 bytes
}

TF_TEST(s02_names_invalid_characters) {
    for (std::string_view bad : {"Pe1a", "Ana Luz", "Ana-Luz", "D'Arc", "Peña\xF0\x9F\x98\x80", "Ana\xC3", "Øyvind"}) {
        TF_CHECK(result_of(bad) == CharCreateResult::CHAR_NAME_INVALID_CHARACTERS);
    }
    TF_CHECK(result_of("Çàèìòùüï") == CharCreateResult::CHAR_CREATE_SUCCESS);
}

TF_TEST(s02_names_three_consecutive) {
    TF_CHECK(result_of("Aaron") == CharCreateResult::CHAR_CREATE_SUCCESS);
    TF_CHECK(result_of("Aaaron") == CharCreateResult::CHAR_NAME_THREE_CONSECUTIVE);
}

TF_TEST(s02_names_normalized_and_keyed) {
    auto check = check_name("pEÑA", test_filter());
    TF_CHECK(check.result == CharCreateResult::CHAR_CREATE_SUCCESS);
    TF_CHECK_EQ(check.display, std::string("Peña"));
    TF_CHECK_EQ(check.key, std::string("pena"));
    TF_CHECK_EQ(name_key("PÉÑA"), std::string("pena"));
    TF_CHECK_EQ(name_key("Pena"), std::string("pena"));
    // NFD input (n + combining tilde) is composed: same display and key.
    auto nfd = check_name("pen\xCC\x83" "a", test_filter());
    TF_CHECK(nfd.result == CharCreateResult::CHAR_CREATE_SUCCESS);
    TF_CHECK_EQ(nfd.display, std::string("Peña"));
    TF_CHECK_EQ(name_key("Çelia"), std::string("celia"));
}

TF_TEST(s02_names_reserved_and_filtered) {
    TF_CHECK(result_of("Admin") == CharCreateResult::CHAR_NAME_RESERVED);
    TF_CHECK(result_of("ÁDMIN") == CharCreateResult::CHAR_NAME_RESERVED);
    TF_CHECK(result_of("Gm") == CharCreateResult::CHAR_NAME_RESERVED);
    TF_CHECK(result_of("Gmalo") == CharCreateResult::CHAR_CREATE_SUCCESS);  // reserved = whole key
    TF_CHECK(result_of("Lamierdaza") == CharCreateResult::CHAR_NAME_PROFANE);  // contains
    TF_CHECK(result_of("Tonto") == CharCreateResult::CHAR_NAME_PROFANE);        // exact
    TF_CHECK(result_of("Tontorron") == CharCreateResult::CHAR_CREATE_SUCCESS);
}
