// Minimal test framework, used until an external one (doctest) is approved.
// Usage:
//   TF_TEST(name_of_test) { TF_CHECK(1 + 1 == 2); TF_CHECK_EQ(a, b); }
#pragma once

#include <functional>
#include <iostream>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

namespace tf::test {

struct TestCase {
    const char* name;
    std::function<void()> fn;
};

inline std::vector<TestCase>& registry() {
    static std::vector<TestCase> tests;
    return tests;
}

inline int& failures_in_current_test() {
    static int failures = 0;
    return failures;
}

struct Registrar {
    Registrar(const char* name, std::function<void()> fn) { registry().push_back({name, std::move(fn)}); }
};

inline void report_failure(const char* file, int line, const std::string& what) {
    ++failures_in_current_test();
    std::cerr << "    " << file << ":" << line << ": " << what << "\n";
}

// Several processes share the tests: shard `index` (from 1) of `count` runs
// one test out of every `count`.
struct Shard {
    std::size_t index = 1;
    std::size_t count = 1;
};

// "2/4" -> {2, 4}; nothing if it is not a valid shard.
inline std::optional<Shard> parse_shard(const std::string& text) {
    std::istringstream in(text);
    Shard shard;
    char slash = 0;
    if (!(in >> shard.index >> slash >> shard.count) || slash != '/' || !in.eof()) return std::nullopt;
    if (shard.index < 1 || shard.index > shard.count) return std::nullopt;
    return shard;
}

// filter: run only tests whose name contains it (tf_tests.exe <filter>).
inline int run_all(const char* filter = nullptr, Shard shard = {}) {
    int failed_tests = 0;
    int run = 0;
    std::size_t position = 0;
    for (const auto& test : registry()) {
        if (position++ % shard.count != shard.index - 1) continue;
        if (filter && std::string(test.name).find(filter) == std::string::npos) continue;
        failures_in_current_test() = 0;
        ++run;
        std::cout << "  ..    " << test.name << "\r" << std::flush;  // a crash still shows which test
        try {
            test.fn();
        } catch (const std::exception& e) {
            report_failure(test.name, 0, std::string("unexpected exception: ") + e.what());
        }
        const bool ok = failures_in_current_test() == 0;
        std::cout << (ok ? "  ok    " : "  FAIL  ") << test.name << std::endl;
        if (!ok) ++failed_tests;
    }
    std::cout << run - failed_tests << " passed, " << failed_tests << " failed\n";
    return failed_tests == 0 ? 0 : 1;
}

}  // namespace tf::test

#define TF_CONCAT_INNER(a, b) a##b
#define TF_CONCAT(a, b) TF_CONCAT_INNER(a, b)

#define TF_TEST(name)                                                            \
    static void name();                                                          \
    static ::tf::test::Registrar TF_CONCAT(tf_registrar_, name)(#name, &name); \
    static void name()

#define TF_CHECK(expr)                                                          \
    do {                                                                        \
        if (!(expr)) ::tf::test::report_failure(__FILE__, __LINE__, "CHECK(" #expr ")"); \
    } while (0)

#define TF_CHECK_EQ(actual, expected)                                                 \
    do {                                                                              \
        /* copies, not references: (actual) may be part of a temporary */            \
        const auto tf_a = (actual);                                                   \
        const auto tf_e = (expected);                                                 \
        if (!(tf_a == tf_e)) {                                                        \
            std::ostringstream tf_msg;                                                \
            tf_msg << "CHECK_EQ(" #actual ", " #expected "): got [" << tf_a           \
                   << "], expected [" << tf_e << "]";                                 \
            ::tf::test::report_failure(__FILE__, __LINE__, tf_msg.str());             \
        }                                                                             \
    } while (0)
