// ContentStore::load_merged: one base file plus the files of its folder.
#include "game/core/content.hpp"
#include "tests/tf_test.hpp"

#include <filesystem>
#include <fstream>
#include <random>

using namespace tf;

TF_TEST(content_load_merged_joins_the_folder_of_the_file) {
    const auto dir = std::filesystem::temp_directory_path() / ("tf_content_" + std::to_string(std::random_device{}()));
    std::filesystem::create_directories(dir / "things" / "rows");
    std::ofstream(dir / "things" / "rows.json") << R"({"notes": "base", "rows": [{"id": 1}], "texts": {"1": "a"}})";
    std::ofstream(dir / "things" / "rows" / "a.json") << R"({"notes": "a", "rows": [{"id": 2}], "texts": {"2": "b"}})";
    std::ofstream(dir / "things" / "rows" / "b.json") << R"({"rows": [{"id": 3}], "other": 5})";
    std::ofstream(dir / "things" / "alone.json") << R"({"rows": []})";
    {
        ContentStore content(dir);
        const auto data = content.load_merged("things/rows.json");
        TF_CHECK(data.has_value());
        if (data) {
            TF_CHECK_EQ(data->at("rows").size(), 3u);
            TF_CHECK_EQ(data->at("rows")[2].at("id").get<int>(), 3);
            TF_CHECK_EQ(data->at("texts").size(), 2u);
            TF_CHECK_EQ(data->at("notes").get<std::string>(), std::string("base"));
            TF_CHECK_EQ(data->at("other").get<int>(), 5);
        }
        TF_CHECK(content.load_merged("things/alone.json").has_value());  // the folder is optional
        TF_CHECK(content.errors().empty());
        TF_CHECK(!content.load_merged("things/none.json").has_value());
    }
    std::ofstream(dir / "things" / "rows" / "c.json") << "{ broken";
    ContentStore content(dir);
    TF_CHECK(!content.load_merged("things/rows.json").has_value());  // never half of the content
    TF_CHECK(!content.errors().empty());
    std::filesystem::remove_all(dir);
}
