// Blueprints of towns and dungeons (server/data/s22_worldgen/structures/README.md).
#include "game/systems/s22_worldgen/blueprint.hpp"
#include "tests/tf_test.hpp"

#include <string>

using namespace tf;
using namespace tf::worldgen;

namespace {

struct Catalogues {
    TerrainCatalog terrain;
    ObjectTypes objects;
};

const Catalogues& catalogues() {
    static const Catalogues all = [] {
        Catalogues c;
        const std::filesystem::path shared = TF_SHARED_DATA_DIR;
        std::string error;
        const auto terrain = read_json_file(shared / "terrain.json", error);
        for (const auto& t : (*terrain)["terrains"]) {
            const auto id = t["id"].get<std::uint8_t>();
            c.terrain.by_id[id] = {id, t["code"].get<std::string>(), t["walkable"].get<bool>(), false, false};
            c.terrain.exists[id] = true;
        }
        load_object_types(*read_json_file(shared / "world_objects.json", error), c.objects, error);
        return c;
    }();
    return all;
}

std::optional<Blueprint> parse(const char* text, std::string* reason = nullptr) {
    std::string error;
    auto result = parse_blueprint(nlohmann::json::parse(text), catalogues().terrain, catalogues().objects, error);
    if (reason) *reason = error;
    return result;
}

bool tile_free(const Blueprint& b, int x, int y) {
    for (int j = 0; j <= 1; ++j) {
        for (int i = 0; i <= 1; ++i) {
            const auto corner = b.corner(x + i, y + j);
            if (corner != Blueprint::kKeep && !catalogues().terrain.walkable(corner)) return false;
        }
    }
    return true;
}

}  // namespace

TF_TEST(blueprint_reads_ground_marks_and_objects) {
    const auto b = parse(R"({"name":"x","legend":{".":{"terrain":"cobble"},"a":{"terrain":"dirt","mark":"inn"},
        "t":{"object":"torch"}},"rows":["....",". a.","t"],"marks":{"boss":[2.25,1.75]}})");
    TF_CHECK(b.has_value());
    if (!b) return;
    TF_CHECK_EQ(b->width, 4);
    TF_CHECK_EQ(b->height, 3);
    TF_CHECK_EQ(static_cast<int>(b->corner(0, 0)), static_cast<int>(*catalogues().terrain.find("cobble")));
    TF_CHECK_EQ(static_cast<int>(b->corner(1, 1)), static_cast<int>(Blueprint::kKeep));  // a space
    TF_CHECK_EQ(static_cast<int>(b->corner(3, 2)), static_cast<int>(Blueprint::kKeep));  // past the end of the row
    TF_CHECK_EQ(b->marks.at("inn").first, 2.5f);
    TF_CHECK_EQ(b->marks.at("boss").second, 1.75f);
    TF_CHECK_EQ(b->objects.size(), std::size_t{1});
    TF_CHECK_EQ(b->objects[0].kind, catalogues().objects.at("torch").kind);
}

TF_TEST(blueprint_blocks_exactly_the_tiles_of_a_building) {
    // build_human_house_small: 4 x 3 tiles, its base centred on corner (4, 5).
    const auto b = parse(R"({"legend":{".":{"terrain":"dirt"},"H":{"terrain":"dirt","object":"build_human_house_small"}},
        "rows":["........","........","........","........","........","....H...","........"]})");
    TF_CHECK(b.has_value());
    if (!b) return;
    for (int y = 0; y < 6; ++y) {
        for (int x = 0; x < 7; ++x) TF_CHECK_EQ(tile_free(*b, x, y), !(x >= 2 && x < 6 && y >= 2 && y < 5));
    }
}

TF_TEST(blueprint_rejects_what_it_cannot_place) {
    std::string error;
    TF_CHECK(!parse(R"({"name":"Aldea","legend":{},"rows":["?"]})", &error));
    TF_CHECK(error.find("Aldea") != std::string::npos);
    TF_CHECK(!parse(R"({"legend":{".":{"terrain":"chocolate"}},"rows":["."]})"));
    TF_CHECK(!parse(R"({"legend":{".":{"object":"castle_in_the_air"}},"rows":["."]})"));
    TF_CHECK(!parse(R"({"legend":{"a":{"mark":"inn"}},"rows":["aa"]})"));                     // repeated mark
    TF_CHECK(!parse(R"({"legend":{"H":{"object":"build_human_inn"}},"rows":["....","H   "]})"));  // does not fit
    TF_CHECK(!parse(R"({"rows":["."]})"));                                                  // no legend
}
