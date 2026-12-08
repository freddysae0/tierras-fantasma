#include "common/crypto.hpp"
#include "tests/tf_test.hpp"

using namespace tf::crypto;

TF_TEST(crypto_random_bytes_have_requested_size_and_differ) {
    const auto a = random_bytes(32);
    const auto b = random_bytes(32);
    TF_CHECK_EQ(a.size(), 32u);
    TF_CHECK(a != b);
}

TF_TEST(crypto_hex_round_trip_and_rejects_bad_input) {
    const Bytes data{0x00, 0xab, 0xff, 0x10};
    TF_CHECK_EQ(to_hex(data), std::string("00abff10"));
    TF_CHECK(from_hex("00ABff10") == data);
    TF_CHECK(!from_hex("abc"));
    TF_CHECK(!from_hex("zz"));
}

TF_TEST(crypto_sha256_matches_known_vector) {
    TF_CHECK_EQ(to_hex(sha256(std::string_view("abc"))),
                std::string("ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad"));
}

TF_TEST(crypto_argon2id_verifies_right_password_only) {
    const Argon2Params fast{1024, 1, 1};  // cheap parameters: tests only
    const auto phc = argon2id_hash("secreto123", fast);
    TF_CHECK(phc.rfind("$argon2id$v=19$", 0) == 0);
    TF_CHECK(argon2id_verify(phc, "secreto123"));
    TF_CHECK(!argon2id_verify(phc, "secreto124"));
    TF_CHECK(!argon2id_verify("not a hash", "secreto123"));
}

TF_TEST(crypto_constant_time_compare) {
    TF_CHECK(equal_constant_time(Bytes{1, 2, 3}, Bytes{1, 2, 3}));
    TF_CHECK(!equal_constant_time(Bytes{1, 2, 3}, Bytes{1, 2, 4}));
    TF_CHECK(!equal_constant_time(Bytes{1, 2}, Bytes{1, 2, 3}));
}
