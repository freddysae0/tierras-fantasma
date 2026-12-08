// Unit tests of the pure rules of the chat: text cleaning, filter, language
// conversion and anti-flood limits (docs/sistemas/14-chat.md).
#include "game/systems/s14_chat/chat_filter.hpp"
#include "game/systems/s14_chat/chat_language.hpp"
#include "game/systems/s14_chat/chat_limits.hpp"
#include "game/systems/s14_chat/chat_text.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::s14;

namespace {

ChatFilter sample_filter() {
    ChatFilter filter;
    filter.add_rule(1, "malo", "word", "block", "insulto");
    filter.add_rule(2, "tonto", "word", "mask", "insulto");
    filter.add_rule(3, "feo", "substring", "mask", "insulto");
    filter.add_rule(4, "email", "detector", "block", "datos_personales");
    filter.add_rule(5, "phone", "detector", "block", "datos_personales");
    filter.add_rule(6, "url", "detector", "block", "enlace");
    filter.add_rule(7, "handle", "detector", "block", "datos_personales");
    filter.add_allowed("Feodora");
    filter.add_tld("com");
    filter.add_tld("es");
    return filter;
}

LanguageTable sample_language() {
    LanguageTable table;
    for (const char* w : {"ka", "lo", "mir", "tov"}) table.add_word(Faction::seal, 1, w);
    for (const char* w : {"kaldo", "mirun", "tovesh"}) table.add_word(Faction::seal, 2, w);
    for (const char* w : {"kalovir", "suranel"}) table.add_word(Faction::seal, 3, w);
    return table;
}

}  // namespace

TF_TEST(chat_text_removes_control_bidi_and_zero_width_characters) {
    // "ho​la‮\x01 mundo" -> "hola mundo"
    const auto clean = clean_text("ho\xE2\x80\x8Bla\xE2\x80\xAE\x01 mundo\x7F");
    TF_CHECK(clean.has_value());
    if (clean) {
        TF_CHECK_EQ(clean->text, std::string("hola mundo"));
        TF_CHECK_EQ(clean->code_points, 10u);
    }
    const auto only_invisible = clean_text("\xE2\x80\x8B\xE2\x80\x8C\xEF\xBB\xBF  ");
    TF_CHECK(only_invisible && only_invisible->text.empty());
    TF_CHECK(!clean_text("\xC3").has_value());          // truncated sequence
    TF_CHECK(!clean_text("\xC0\xAF").has_value());      // overlong
    TF_CHECK(!clean_text("\xED\xA0\x80").has_value());  // surrogate
}

TF_TEST(chat_text_counts_code_points_not_bytes) {
    const auto clean = clean_text("ñandú");
    TF_CHECK(clean && clean->code_points == 5u);
}

TF_TEST(chat_text_folds_look_alikes_separators_and_repeats) {
    TF_CHECK_EQ(fold_word("M4L0"), std::string("malo"));
    TF_CHECK_EQ(fold_word("m.a.l.o"), std::string("malo"));
    TF_CHECK_EQ(fold_word("maaaalo"), std::string("malo"));
    TF_CHECK_EQ(fold_word("Málo!"), std::string("malo"));
    TF_CHECK_EQ(fold_word("$4p0"), std::string("sapo"));
}

TF_TEST(chat_filter_blocks_variants_of_a_blocked_word) {
    const auto filter = sample_filter();
    for (const char* text : {"eres malo", "eres m4l0", "eres m.a.l.o", "eres maaaalo", "eres m a l o"}) {
        TF_CHECK(filter.apply(text).result == FilterResult::blocked);
    }
    const auto clean = filter.apply("hola amigo");
    TF_CHECK(clean.result == FilterResult::clean);
    TF_CHECK_EQ(clean.text, std::string("hola amigo"));
}

TF_TEST(chat_filter_masks_with_asterisks_of_the_same_length) {
    const auto filter = sample_filter();
    const auto out = filter.apply("eres  t0nt0 y muy feote");
    TF_CHECK(out.result == FilterResult::masked);
    TF_CHECK_EQ(out.text, std::string("eres  ***** y muy *****"));
    // Allowed word containing a substring rule is not masked.
    TF_CHECK(filter.apply("vamos a Feodora").result == FilterResult::clean);
}

TF_TEST(chat_filter_blocks_personal_data_everywhere) {
    const auto filter = sample_filter();
    TF_CHECK(filter.apply("llamame al 600 12 34 56").result == FilterResult::blocked);
    TF_CHECK(filter.apply("tel 600-123-456").result == FilterResult::blocked);
    TF_CHECK(filter.apply("escribe a pepe@correo.es").result == FilterResult::blocked);
    TF_CHECK(filter.apply("pepe arroba correo punto es").result == FilterResult::blocked);
    TF_CHECK(filter.apply("mira tienda.com").result == FilterResult::blocked);
    TF_CHECK(filter.apply("entra en www.algo.net").result == FilterResult::blocked);
    TF_CHECK(filter.apply("sigueme @pepito").result == FilterResult::blocked);
    // Not personal data: short numbers and a sentence with a dot.
    TF_CHECK(filter.apply("somos 25 en la brecha. vamos").result == FilterResult::clean);
}

TF_TEST(chat_filter_rejects_unknown_rules) {
    ChatFilter filter;
    TF_CHECK(!filter.add_rule(1, "x", "regex", "block", "spam"));
    TF_CHECK(!filter.add_rule(2, "x", "word", "explode", "spam"));
    TF_CHECK(!filter.add_rule(3, "email", "detector", "mask", "datos_personales"));
    TF_CHECK(!filter.add_rule(4, "telepathy", "detector", "block", "spam"));
    TF_CHECK_EQ(filter.rule_count(), 0u);
}

TF_TEST(chat_language_is_deterministic_and_keeps_word_count) {
    const auto table = sample_language();
    const auto a = table.garble(Faction::seal, "Hola amigos de la frontera!");
    const auto b = table.garble(Faction::seal, "Hola amigos de la frontera!");
    TF_CHECK_EQ(a, b);
    TF_CHECK_EQ(split_words(a).size(), 5u);
    TF_CHECK(a.find("Hola") == std::string::npos);
    TF_CHECK(a.find("frontera") == std::string::npos);
    TF_CHECK_EQ(a.back(), '!');
    // Same word, same sound, wherever it appears.
    const auto twice = table.garble(Faction::seal, "piedra piedra");
    const auto words = split_words(twice);
    TF_CHECK(words.size() == 2u && words[0] == words[1]);
    TF_CHECK(!table.has_language(Faction::veil));
}

TF_TEST(chat_limits_sixth_message_in_ten_seconds_waits_for_the_oldest) {
    RateWindow window;
    const RateRule rule{5, 10'000};
    for (int i = 0; i < 5; ++i) TF_CHECK(!window.try_take(1'000u * static_cast<unsigned>(i), rule).has_value());
    const auto wait = window.try_take(4'500, rule);  // oldest at 0 ms expires at 10 000
    TF_CHECK(wait.has_value());
    if (wait) TF_CHECK_EQ(*wait, 6u);
    TF_CHECK(!window.try_take(10'000, rule).has_value());
}

TF_TEST(chat_limits_duplicates_expire_after_the_window) {
    DuplicateGuard guard;
    guard.remember(42, 0, 0);
    TF_CHECK(guard.is_duplicate(42, 0, 29'000, 30'000));
    TF_CHECK(!guard.is_duplicate(42, 1, 29'000, 30'000));  // other chat type
    TF_CHECK(!guard.is_duplicate(42, 0, 31'000, 30'000));
}
