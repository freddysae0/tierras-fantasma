// "Sigilo" in docs/sistemas/08-criaturas-y-pnj.md: a creature only sees someone in
// stealth up close and in front, farther the more levels it has over them.
#include "game/core/contracts/s06_spells.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/systems/s08_creatures/tests/creatures_fakes.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::s08;
using namespace tf::s08::test;
using namespace std::chrono_literals;

namespace {

constexpr float kCentres = 0.35f + 0.4f;  // wolf radius + player radius

class Hidden final : public ISpells {
public:
    std::uint32_t flags = 0;
    bool cast(Entity&, std::uint32_t, ObjectGuid) override { return false; }
    bool apply_aura(Entity&, std::uint32_t, ObjectGuid, std::uint32_t) override { return false; }
    void remove_aura(Entity&, std::uint32_t) override {}
    bool has_aura(const Entity&, std::uint32_t) const override { return false; }
    bool knows_spell(const Player&, std::uint32_t) const override { return false; }
    void learn_spell(Player&, std::uint32_t) override {}
    std::int32_t aura_stat_modifier(const Entity&, std::uint8_t) const override { return 0; }
    std::uint32_t control_flags(const Entity& unit) const override { return unit.guid().type() == GuidType::player ? flags : 0; }
};

// Whether a level 6 wolf at the origin, looking `facing`, attacks a player to its
// east at that distance (edge to edge).
bool notices(std::uint32_t flags, float distance, Facing facing = Facing::east, std::uint8_t player_level = 6) {
    Fixture f;
    auto spells = std::make_shared<Hidden>();
    spells->flags = flags;
    f.tw.world().services().provide<ISpells>(spells);
    f.tw.tick();
    Creature& wolf = f.spawn(1, 0, 0, 6);
    wolf.position.facing = facing;
    auto client = f.tw.connect();
    f.tw.spawn_player(client, {.name = "Aldara", .level = player_level, .position = {0, distance + kCentres, 0, Facing::west}});
    f.tw.advance(300ms);
    return f.state(wolf).state == AiState::combat;
}

}  // namespace

TF_TEST(creatures_stealth_is_seen_only_up_close_and_in_front) {
    TF_CHECK(notices(0, 5.0f));
    TF_CHECK(notices(0, 5.0f, Facing::west));  // without stealth, its back sees as well as its face
    TF_CHECK(!notices(ISpells::control_stealthed, 3.2f));
    TF_CHECK(notices(ISpells::control_stealthed, 2.8f));
    TF_CHECK(!notices(ISpells::control_stealthed, 0.8f, Facing::west));
    TF_CHECK(!notices(ISpells::control_stealthed, 0.8f, Facing::north));  // the side is not the front
    TF_CHECK(notices(ISpells::control_stealthed, 0.3f, Facing::west));
}

TF_TEST(creatures_stealth_depends_on_the_level_difference) {
    TF_CHECK(notices(ISpells::control_stealthed, 4.3f, Facing::east, 3));   // 3 levels over: 4.5
    TF_CHECK(!notices(ISpells::control_stealthed, 2.2f, Facing::east, 8));  // 2 under: 2
    TF_CHECK(notices(ISpells::control_stealthed, 1.8f, Facing::east, 8));
}

TF_TEST(creatures_never_see_the_invisible) {
    TF_CHECK(!notices(ISpells::control_invisible, 0.2f));
}
