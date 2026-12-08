// The client reads the reputation factions and tier names from
// shared/data/reputation.json; the server from server/data/s16_quests/.
// Both files must stay identical: edit one, copy it over the other.
#include "tests/tf_test.hpp"

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>

namespace {

std::string read_all(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::stringstream buffer;
    buffer << in.rdbuf();
    return buffer.str();
}

}  // namespace

TF_TEST(quests_reputation_json_is_the_same_for_server_and_client) {
    const auto server_copy = read_all(std::filesystem::path(TF_DATA_DIR) / "s16_quests" / "reputation.json");
    const auto shared_copy = read_all(std::filesystem::path(TF_SHARED_DATA_DIR) / "reputation.json");
    TF_CHECK(!server_copy.empty());
    TF_CHECK(server_copy == shared_copy);
}
