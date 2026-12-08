// CharacterPart of system 13: professions, recipes and Vigor survive a
// save/load, and Vigor also regenerates while offline.
#include "game/systems/s13_professions/tests/s13_fixture.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::s13;
using namespace tf::s13::test;

namespace {

void save_and_reload(Fixture& f) {
    bool saved = false;
    f.tw.world().characters().save(*f.player, [&](bool ok) { saved = ok; });
    TF_CHECK(saved);
    f.player->remove<ProfessionState>();
    bool loaded = false;
    f.tw.world().characters().load(f.player->guid(), [&](bool ok, std::vector<CharacterPart::Apply> applies) {
        loaded = ok;
        for (auto& apply : applies) apply(*f.player);
    });
    TF_CHECK(loaded);
}

}  // namespace

TF_TEST(professions_persist_skills_recipes_and_vigor) {
    Fixture f;
    TF_CHECK_EQ(f.learn(kMining), code(ProfessionResult::PROF_OK));
    TF_CHECK_EQ(f.learn(kAlchemy), code(ProfessionResult::PROF_OK));
    f.state().professions[kAlchemy].skill = 33;
    f.state().vigor = 40;
    save_and_reload(f);
    TF_CHECK_EQ(f.professions->skill(*f.player, kMining), std::uint16_t{1});
    TF_CHECK_EQ(f.professions->skill(*f.player, kAlchemy), std::uint16_t{33});
    TF_CHECK_EQ(f.state().professions[kAlchemy].max_skill, std::uint16_t{75});
    TF_CHECK(f.professions->knows_recipe(*f.player, 101));
    TF_CHECK(f.professions->knows_recipe(*f.player, 501));
    TF_CHECK_EQ(f.professions->vigor(*f.player), std::uint16_t{40});

    // Unlearning is saved too: the rows go away.
    f.client.send(Opcode::CMSG_UNLEARN_PROFESSION, [](ByteBuffer& b) {
        b.write_u32(kAlchemy);
        b.write_u8(1);
    });
    f.tw.tick();
    save_and_reload(f);
    TF_CHECK_EQ(f.professions->skill(*f.player, kAlchemy), std::uint16_t{0});
    TF_CHECK(!f.professions->knows_recipe(*f.player, 501));
}

TF_TEST(professions_persist_vigor_regenerates_offline) {
    Fixture f;
    f.state().vigor = 40;
    bool saved = false;
    f.tw.world().characters().save(*f.player, [&](bool ok) { saved = ok; });
    TF_CHECK(saved);
    // One hour offline: 10 points at one every 6 minutes.
    f.tw.characters_db()
        .prepare("UPDATE character_vigor SET updated_at = updated_at - 3600 WHERE guid = ?1")
        .bind(1, static_cast<std::int64_t>(f.player->guid().counter()))
        .run();
    f.player->remove<ProfessionState>();
    f.tw.world().characters().load(f.player->guid(), [&](bool, std::vector<CharacterPart::Apply> applies) {
        for (auto& apply : applies) apply(*f.player);
    });
    TF_CHECK_EQ(f.professions->vigor(*f.player), std::uint16_t{50});
}

TF_TEST(professions_persist_new_character_starts_with_full_vigor) {
    Fixture f;
    f.player->remove<ProfessionState>();
    f.tw.world().characters().load(f.player->guid(), [&](bool, std::vector<CharacterPart::Apply> applies) {
        for (auto& apply : applies) apply(*f.player);
    });
    TF_CHECK_EQ(f.professions->vigor(*f.player), std::uint16_t{100});
    TF_CHECK(f.state().professions.empty());
}
