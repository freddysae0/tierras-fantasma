// A resurrection spell reaches the corpse, wherever the spirit is (07, R11).
#include "game/core/contracts/s07_death.hpp"
#include "game/systems/s06_spells/tests/spells_fixture.hpp"

using namespace tf;
using namespace tf::test;
using namespace tf::test::s06;
using std::chrono::milliseconds;

namespace {

class FakeDeath final : public IDeath {
public:
    std::optional<Position> corpse;
    int resurrected = 0;
    void kill_player(Player&, ObjectGuid) override {}
    bool is_ghost(const Player&) const override { return false; }
    void resurrect(Player&, float) override { ++resurrected; }
    std::optional<Position> corpse_position(const Player&) const override { return corpse; }
};

struct Scene {
    SpellsWorld sw;
    std::shared_ptr<FakeDeath> death = std::make_shared<FakeDeath>();
    FakeClient a = sw.tw.connect(), b = sw.tw.connect();
    Player& healer = sw.mage(a, "Aldara", 0.0f);
    Player& fallen = sw.mage(b, "Bran", 5.0f);
    Scene() {
        sw.tw.world().services().provide<IDeath>(death);
        sw.spells().learn_spell(healer, 199);
        sw.stats->of(fallen).health = 0;
        death->corpse = fallen.position;
        a.take_received();
    }
};

}  // namespace

TF_TEST(spells_resurrect_reaches_the_corpse_when_the_spirit_is_far) {
    Scene s;
    s.fallen.position.x = 300.0f;  // released: the spirit is at a graveyard
    s.sw.cast(s.a, 199, s.fallen.guid());
    TF_CHECK_EQ(int(failure_reason(s.a)), 0xFF);
    s.sw.tw.advance(milliseconds(1100));
    TF_CHECK_EQ(s.death->resurrected, 1);
}

TF_TEST(spells_resurrect_goes_on_if_the_spirit_leaves_while_casting) {
    Scene s;
    s.sw.cast(s.a, 199, s.fallen.guid());
    s.sw.tw.advance(milliseconds(300));
    s.fallen.position.x = 300.0f;
    s.sw.tw.advance(milliseconds(900));
    TF_CHECK_EQ(s.death->resurrected, 1);
}

TF_TEST(spells_resurrect_does_not_work_beside_the_spirit_but_far_from_the_corpse) {
    Scene s;
    s.death->corpse->x = 300.0f;
    s.sw.cast(s.a, 199, s.fallen.guid());
    TF_CHECK_EQ(int(failure_reason(s.a)), int(reason(SpellFailReason::SPELL_FAILED_OUT_OF_RANGE)));
    s.sw.tw.advance(milliseconds(1100));
    TF_CHECK_EQ(s.death->resurrected, 0);
}
