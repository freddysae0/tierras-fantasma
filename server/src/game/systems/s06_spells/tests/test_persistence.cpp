// S7: character_spell, character_talent and character_aura (case 17).
#include "game/systems/s06_spells/spells.hpp"
#include "game/systems/s06_spells/tests/spells_fixture.hpp"

using namespace tf;
using namespace tf::test;
using namespace tf::test::s06;
using std::chrono::milliseconds;

TF_TEST(spells_persist_spells_talents_and_auras_with_time_left_case_17) {
    SpellsWorld sw;
    auto client = sw.tw.connect();
    Player& p = sw.mage(client, "Aldara", 0.0f, 10);
    Creature& wolf = sw.creature(1.0f);
    auto& sp = sw.spells();
    sp.learn_spell(p, 122);
    client.send(Opcode::CMSG_LEARN_TALENT, [](ByteBuffer& b) {
        b.write_u8(0);
        b.write_u8(0);
    });
    sw.tw.tick();
    sp.apply_aura(p, 104, p.guid());        // 30 min buff
    sp.apply_aura(p, 107, wolf.guid());     // stun: never saved
    sw.tw.advance(milliseconds(8 * 60 * 1000), milliseconds(1000));  // 22 min left
    TF_CHECK(sp.has_aura(p, 104));

    bool saved = false;
    sw.tw.world().characters().save(p, [&](bool ok) { saved = ok; });
    TF_CHECK(saved);
    const ObjectGuid guid = p.guid();
    sw.tw.world().remove_player(guid);

    // Load into a fresh Player (as 02 does when the character logs in again).
    sw.tw.advance(milliseconds(60000), milliseconds(1000));  // offline time does not count
    std::vector<CharacterPart::Apply> applies;
    sw.tw.world().characters().load(guid, [&](bool ok, std::vector<CharacterPart::Apply> a) {
        TF_CHECK(ok);
        applies = std::move(a);
    });
    auto again = sw.tw.connect();
    auto fresh = std::make_unique<Player>(guid);
    fresh->session_id = again.session().id();
    fresh->class_id = 7;
    fresh->race_id = 1;
    fresh->level = 10;
    Player& back = sw.tw.world().add_player(std::move(fresh));
    for (auto& apply : applies) apply(back);

    TF_CHECK(sp.knows_spell(back, 122));
    TF_CHECK(sp.knows_spell(back, 100));
    TF_CHECK(sp.knows_spell(back, 117));  // talent spell
    TF_CHECK(!sp.has_aura(back, 107));
    const auto* state = back.get<spells::AuraState>();
    TF_CHECK(state != nullptr);
    if (state) {
        auto it = std::find_if(state->auras.begin(), state->auras.end(), [](const spells::Aura& a) { return a.spell->spell_id == 104; });
        TF_CHECK(it != state->auras.end());
        if (it != state->auras.end()) TF_CHECK_EQ(it->expires_at - sw.tw.world().now_ms(), 22u * 60u * 1000u);
    }
    TF_CHECK_EQ(sp.aura_stat_modifier(back, static_cast<std::uint8_t>(Stat::stamina)), 10);
}
