// S5, S6: spellbook, class trainer, racials and talents (cases 1, 3, 4, 6, 7).
#include "game/systems/s06_spells/spells.hpp"
#include "game/systems/s06_spells/tests/spells_fixture.hpp"

using namespace tf;
using namespace tf::test;
using namespace tf::test::s06;
using std::chrono::milliseconds;

namespace {

std::uint8_t talent_result(FakeClient& client) {
    auto packet = client.expect(Opcode::SMSG_TALENTS);
    if (!packet) return 0xFF;
    ByteBuffer copy(std::span(packet->payload.data()));
    return copy.read_u8().value_or(0xFF);
}

void learn_talent(SpellsWorld& sw, FakeClient& client, std::uint8_t row, std::uint8_t column) {
    client.take_received();
    client.send(Opcode::CMSG_LEARN_TALENT, [&](ByteBuffer& b) {
        b.write_u8(row);
        b.write_u8(column);
    });
    sw.tw.tick();
}

std::uint8_t buy(SpellsWorld& sw, FakeClient& client, ObjectGuid npc, std::uint32_t spell_id) {
    client.take_received();
    client.send(Opcode::CMSG_TRAINER_BUY_SPELL, [&](ByteBuffer& b) {
        b.write_u64(npc.raw);
        b.write_u32(spell_id);
    });
    sw.tw.tick();
    auto packet = client.expect(Opcode::SMSG_TRAINER_BUY_RESULT);
    if (!packet) return 0xFF;
    ByteBuffer copy(std::span(packet->payload.data()));
    copy.read_u32();
    return copy.read_u8().value_or(0xFF);
}

Creature& trainer(SpellsWorld& sw, float x) {
    CreatureInfo info;
    info.entry = 50;
    info.npc_flags = static_cast<std::uint32_t>(NpcFlag::trainer);
    info.trainer_id = 7;
    sw.creatures->templates[50] = info;
    Creature& npc = sw.creature(x, 50);
    npc.faction = Faction::seal;
    return npc;
}

}  // namespace

TF_TEST(spells_book_new_character_knows_level_1_and_racial_case_1) {
    SpellsWorld sw;
    auto client = sw.tw.connect();
    PlayerSpec spec;
    spec.class_id = 7;
    spec.race_id = 1;
    Player& p = sw.tw.spawn_player(client, spec);
    sw.tw.world().events().publish(PlayerEnteredWorld{p.guid(), true});
    const auto* knowledge = p.get<spells::SpellKnowledge>();
    TF_CHECK(knowledge != nullptr);
    if (knowledge) {
        TF_CHECK_EQ(knowledge->known.size(), 3u);  // 100, 101 (class, level 1) + 114 (human racial)
        TF_CHECK(knowledge->known.contains(100) && knowledge->known.contains(101) && knowledge->known.contains(114));
    }
    TF_CHECK_EQ(client.count(Opcode::SMSG_SPELLBOOK), 1u);
    TF_CHECK_EQ(client.count(Opcode::SMSG_TALENTS), 1u);

    // Real data: every class gets its own level 1 spells and nothing of other classes.
    test::TestWorld real({"s06_spells"});
    auto c2 = real.connect();
    PlayerSpec rogue;
    rogue.class_id = 4;
    rogue.race_id = 3;
    Player& r = real.spawn_player(c2, rogue);
    real.world().events().publish(PlayerEnteredWorld{r.guid(), true});
    const auto& known = r.get<spells::SpellKnowledge>()->known;
    TF_CHECK_EQ(known.size(), 3u);  // Puñalada, Sigilo, Paso entre la niebla
    TF_CHECK(known.contains(4001) && known.contains(4002) && known.contains(20003));
}

TF_TEST(spells_trainer_money_level_and_known_cases_3_4) {
    SpellsWorld sw;
    auto client = sw.tw.connect();
    Player& p = sw.mage(client, "Aldara", 0.0f, 10);
    Creature& npc = trainer(sw, 2.0f);

    sw.money->copper = 50;
    TF_CHECK_EQ(buy(sw, client, npc.guid(), 122), static_cast<std::uint8_t>(TrainerBuyResult::TRAINER_BUY_NOT_ENOUGH_MONEY));
    TF_CHECK_EQ(sw.money->copper, 50u);
    TF_CHECK(!sw.spells().knows_spell(p, 122));

    sw.money->copper = 1000;
    TF_CHECK_EQ(buy(sw, client, npc.guid(), 122), static_cast<std::uint8_t>(TrainerBuyResult::TRAINER_BUY_OK));
    TF_CHECK_EQ(sw.money->copper, 910u);
    TF_CHECK(sw.spells().knows_spell(p, 122));
    TF_CHECK_EQ(client.count(Opcode::SMSG_SPELLBOOK), 1u);

    TF_CHECK_EQ(buy(sw, client, npc.guid(), 122), static_cast<std::uint8_t>(TrainerBuyResult::TRAINER_BUY_ALREADY_KNOWN));
    TF_CHECK_EQ(buy(sw, client, npc.guid(), 121), static_cast<std::uint8_t>(TrainerBuyResult::TRAINER_BUY_LEVEL_TOO_LOW));
    TF_CHECK_EQ(buy(sw, client, npc.guid(), 120), static_cast<std::uint8_t>(TrainerBuyResult::TRAINER_BUY_NOT_AVAILABLE));
    TF_CHECK_EQ(sw.money->copper, 910u);
}

TF_TEST(spells_trainer_list_states_and_range) {
    SpellsWorld sw;
    auto client = sw.tw.connect();
    sw.mage(client, "Aldara", 0.0f, 5);
    Creature& npc = trainer(sw, 2.0f);
    Creature& far_npc = trainer(sw, 30.0f);

    client.send(Opcode::CMSG_TRAINER_LIST, [&](ByteBuffer& b) { b.write_u64(far_npc.guid().raw); });
    sw.tw.tick();
    TF_CHECK_EQ(client.count(Opcode::SMSG_TRAINER_LIST), 0u);

    client.send(Opcode::CMSG_TRAINER_LIST, [&](ByteBuffer& b) { b.write_u64(npc.guid().raw); });
    sw.tw.tick();
    auto list = client.expect(Opcode::SMSG_TRAINER_LIST);
    TF_CHECK(list.has_value());
    if (list) {
        ByteBuffer r(std::span(list->payload.data()));
        r.read_u64();
        TF_CHECK_EQ(r.read_u8().value_or(0), 3);
        TF_CHECK_EQ(r.read_u32().value_or(0), 121u);
        r.read_u32();
        r.read_u8();
        TF_CHECK_EQ(r.read_u8().value_or(9), static_cast<std::uint8_t>(TrainerSpellState::TRAINER_SPELL_LEVEL_TOO_LOW));
    }
}

TF_TEST(spells_talent_rules_case_6) {
    SpellsWorld sw;
    auto client = sw.tw.connect();
    Player& p = sw.mage(client, "Aldara", 0.0f, 19);

    learn_talent(sw, client, 1, 0);  // row of level 20 at level 19
    TF_CHECK_EQ(talent_result(client), static_cast<std::uint8_t>(TalentResult::TALENT_ROW_LOCKED));

    sw.zones->resting = false;
    learn_talent(sw, client, 0, 0);
    TF_CHECK_EQ(talent_result(client), static_cast<std::uint8_t>(TalentResult::TALENT_NOT_RESTING));
    sw.zones->resting = true;
    sw.combat->fighting = true;
    learn_talent(sw, client, 0, 0);
    TF_CHECK_EQ(talent_result(client), static_cast<std::uint8_t>(TalentResult::TALENT_IN_COMBAT));
    sw.combat->fighting = false;

    learn_talent(sw, client, 0, 0);
    TF_CHECK_EQ(talent_result(client), static_cast<std::uint8_t>(TalentResult::TALENT_OK));
    TF_CHECK(sw.spells().has_aura(p, 117));  // passive talent applied
    TF_CHECK_EQ(sw.spells().aura_stat_modifier(p, static_cast<std::uint8_t>(Stat::strength)), 3);

    sw.tw.advance(milliseconds(10000));
    learn_talent(sw, client, 0, 1);  // second change within 30 s
    TF_CHECK_EQ(talent_result(client), static_cast<std::uint8_t>(TalentResult::TALENT_TOO_SOON));
    sw.tw.advance(milliseconds(20000));
    learn_talent(sw, client, 0, 1);
    TF_CHECK_EQ(talent_result(client), static_cast<std::uint8_t>(TalentResult::TALENT_OK));
    TF_CHECK(!sw.spells().has_aura(p, 117));
    TF_CHECK(sw.spells().knows_spell(p, 118));
    TF_CHECK(!sw.spells().knows_spell(p, 117));
}

TF_TEST(spells_talent_change_removes_previous_aura_case_7) {
    SpellsWorld sw("Spells.TalentChangeCooldownMs = 1000\n");
    auto client = sw.tw.connect();
    Player& p = sw.mage(client, "Aldara", 0.0f, 10);
    learn_talent(sw, client, 0, 1);  // active talent (like Último bastión)
    sw.cast(client, 118, ObjectGuid{});
    TF_CHECK(sw.spells().has_aura(p, 118));
    sw.tw.advance(milliseconds(1000));
    learn_talent(sw, client, 0, 0);
    TF_CHECK_EQ(talent_result(client), static_cast<std::uint8_t>(TalentResult::TALENT_OK));
    TF_CHECK(!sw.spells().has_aura(p, 118));  // in the same tick
}

TF_TEST(spells_talent_level_up_unlocks_a_row) {
    SpellsWorld sw;
    auto client = sw.tw.connect();
    Player& p = sw.mage(client, "Aldara", 0.0f, 9);
    p.level = 10;
    sw.tw.world().events().publish(LevelUp{p.guid(), 9, 10});
    auto packet = client.expect(Opcode::SMSG_TALENTS);
    TF_CHECK(packet.has_value());
    if (packet) {
        ByteBuffer r(std::span(packet->payload.data()));
        r.read_u8();
        TF_CHECK_EQ(r.read_u8().value_or(0), 1);
    }
}
