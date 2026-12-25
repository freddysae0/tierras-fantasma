// The stations of a city stand at the marks of its plan (docs/sistemas/13).
#include "game/core/contracts/s22_terrain.hpp"
#include "game/systems/s13_professions/tests/s13_fixture.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::s13;
using namespace tf::s13::test;

namespace {

constexpr std::uint32_t kBleedingPotion = 501;

// A city at (500, 500) with its alembic 40 tiles away from the square.
class OneCity final : public ITerrain {
public:
    TerrainInfo at(std::uint32_t, float, float) const override { return {}; }
    bool is_walkable(std::uint32_t, float, float) const override { return true; }
    std::uint64_t seed(std::uint32_t) const override { return 1; }
    std::vector<PointOfInterest> points_of_interest(std::uint32_t, PoiKind kind) const override {
        if (kind != PoiKind::capital) return {};
        PointOfInterest city;
        city.poi_id = 9;
        city.kind = kind;
        city.x = city.y = 500.0f;
        city.key = "city_test";
        return {city};
    }
    std::optional<Position> mark(std::string_view key, std::string_view name, std::uint32_t) const override {
        if (key != "city_test" || name != "alembic") return std::nullopt;
        return Position{0, 540.0f, 500.0f, Facing::south};
    }
};

}  // namespace

TF_TEST(professions_city_stations_stand_at_their_marks) {
    Fixture f;
    TF_CHECK_EQ(f.learn(kAlchemy), code(ProfessionResult::PROF_OK));
    f.tw.world().services().provide<ITerrain>(std::make_shared<OneCity>());
    f.inventory->items[kRue] = 1;
    f.inventory->items[kSage] = 1;
    f.player->position = Position{0, 500.0f, 500.0f, Facing::south};  // the square: no alembic there
    TF_CHECK((f.craft(kBleedingPotion, 1)) == (std::vector<std::uint8_t>{code(CraftResult::CRAFT_NO_STATION)}));
    f.player->position = Position{0, 541.0f, 500.0f, Facing::south};
    const auto result = f.craft(kBleedingPotion, 1);
    TF_CHECK(!result.empty() && result.front() != code(CraftResult::CRAFT_NO_STATION));
}
