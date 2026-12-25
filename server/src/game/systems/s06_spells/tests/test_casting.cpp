// S2, S3: casting (cast time, movement, GCD, cooldowns, cost, range, knowledge)
// and the direct effects (damage, healing, scaling).
#include "common/metrics.hpp"
#include "game/systems/s06_spells/tests/spells_fixture.hpp"

using namespace tf;
using namespace tf::test;
using namespace tf::test::s06;

TF_TEST(spells_cast_with_cast_time_spends_and_damages_at_the_end) {
    SpellsWorld sw;
    auto client = sw.tw.connect();
    Player& mage = sw.mage(client, "Aldara");
    Creature& wolf = sw.creature(5.0f);

    sw.cast(client, 100, wolf.guid());  // Bolt: 2 s, 10 mana, 20 damage at level 1
    TF_CHECK_EQ(client.count(Opcode::SMSG_SPELL_START), 1u);
    TF_CHECK_EQ(sw.stats->of(mage).power, 100);  // nothing spent while casting
    TF_CHECK_EQ(sw.stats->of(wolf).health, 1000);

    sw.tw.advance(std::chrono::milliseconds(2000));
    TF_CHECK_EQ(sw.stats->of(mage).power, 90);
    TF_CHECK_EQ(sw.stats->of(wolf).health, 980);
    TF_CHECK_EQ(client.count(Opcode::SMSG_SPELL_GO), 1u);
}

TF_TEST(spells_cast_scaling_by_level_case_2) {
    SpellsWorld sw;
    auto client = sw.tw.connect();
    sw.mage(client, "Aldara", 0.0f, 10);
    Creature& wolf = sw.creature(5.0f);
    sw.cast(client, 100, wolf.guid());
    sw.tw.advance(std::chrono::milliseconds(2000));
    TF_CHECK_EQ(sw.stats->of(wolf).health, 1000 - 47);  // 20 + 3 x (10 - 1)
}

TF_TEST(spells_cast_moving_interrupts_without_cost) {
    SpellsWorld sw;
    auto client = sw.tw.connect();
    Player& mage = sw.mage(client, "Aldara");
    Creature& wolf = sw.creature(5.0f);
    sw.cast(client, 100, wolf.guid());
    sw.tw.advance(std::chrono::milliseconds(1000));
    client.take_received();

    Position from = mage.position;
    mage.position.x += 0.2f;
    sw.tw.world().events().publish(EntityMoved{mage.guid(), from, mage.position});
    TF_CHECK_EQ(failure_reason(client), reason(SpellFailReason::SPELL_FAILED_MOVED));
    sw.tw.advance(std::chrono::milliseconds(2000));
    TF_CHECK_EQ(sw.stats->of(mage).power, 100);
    TF_CHECK_EQ(sw.stats->of(wolf).health, 1000);
}

TF_TEST(spells_cast_gcd_and_cooldown) {
    SpellsWorld sw;
    auto client = sw.tw.connect();
    sw.mage(client, "Aldara");
    Creature& wolf = sw.creature(1.0f);

    sw.cast(client, 101, wolf.guid(), 1);  // Strike: instant, 6 s cooldown
    TF_CHECK_EQ(sw.stats->of(wolf).health, 990);
    TF_CHECK_EQ(client.count(Opcode::SMSG_COOLDOWN), 1u);
    client.take_received();

    sw.cast(client, 100, wolf.guid(), 2);  // inside the GCD
    TF_CHECK_EQ(failure_reason(client), reason(SpellFailReason::SPELL_FAILED_GCD_ACTIVE));

    sw.tw.advance(std::chrono::milliseconds(1500));
    sw.cast(client, 101, wolf.guid(), 3);  // GCD over, cooldown not
    TF_CHECK_EQ(failure_reason(client), reason(SpellFailReason::SPELL_FAILED_ON_COOLDOWN));

    sw.tw.advance(std::chrono::milliseconds(4600));
    sw.cast(client, 101, wolf.guid(), 4);
    TF_CHECK_EQ(sw.stats->of(wolf).health, 980);
}

TF_TEST(spells_cast_rejects_no_power_out_of_range_and_bad_target) {
    SpellsWorld sw;
    auto client = sw.tw.connect();
    Player& mage = sw.mage(client, "Aldara");
    Creature& far_wolf = sw.creature(20.0f);
    Creature& wolf = sw.creature(1.0f);

    sw.cast(client, 101, far_wolf.guid(), 1);
    TF_CHECK_EQ(failure_reason(client), reason(SpellFailReason::SPELL_FAILED_OUT_OF_RANGE));
    sw.cast(client, 101, mage.guid(), 2);  // an enemy spell on oneself
    TF_CHECK_EQ(failure_reason(client), reason(SpellFailReason::SPELL_FAILED_BAD_TARGET));
    sw.stats->of(mage).power = 2;
    sw.cast(client, 101, wolf.guid(), 3);
    TF_CHECK_EQ(failure_reason(client), reason(SpellFailReason::SPELL_FAILED_NO_POWER));
}

TF_TEST(spells_cast_not_known_case_5) {
    SpellsWorld sw;
    auto client = sw.tw.connect();
    sw.mage(client, "Aldara");
    Creature& wolf = sw.creature(1.0f);
    const auto before = metrics().counter("spell_not_known_attempt");
    sw.cast(client, 120, wolf.guid());  // a warrior spell
    TF_CHECK_EQ(failure_reason(client), reason(SpellFailReason::SPELL_FAILED_NOT_KNOWN));
    TF_CHECK_EQ(metrics().counter("spell_not_known_attempt"), before + 1);
    TF_CHECK_EQ(sw.stats->of(wolf).health, 1000);
}

TF_TEST(spells_cast_heal_and_cancel) {
    SpellsWorld sw;
    auto a = sw.tw.connect();
    auto b = sw.tw.connect();
    Player& healer = sw.mage(a, "Aldara");
    Player& friend_ = sw.mage(b, "Bran", 2.0f);
    sw.spells().learn_spell(healer, 103);
    sw.stats->of(friend_).health = 500;
    sw.cast(a, 103, friend_.guid());
    TF_CHECK_EQ(sw.stats->of(friend_).health, 530);

    Creature& wolf = sw.creature(3.0f);
    sw.tw.advance(std::chrono::milliseconds(1500));
    a.take_received();
    sw.cast(a, 100, wolf.guid());
    a.send(Opcode::CMSG_CANCEL_CAST, [](ByteBuffer& w) { w.write_u32(100); });
    sw.tw.tick();
    TF_CHECK_EQ(failure_reason(a), reason(SpellFailReason::SPELL_FAILED_CANCELLED));
    sw.tw.advance(std::chrono::milliseconds(2500));
    TF_CHECK_EQ(sw.stats->of(wolf).health, 1000);
}

TF_TEST(spells_cast_server_side_and_spell_cast_event) {
    SpellsWorld sw;
    Creature& caster = sw.creature(0.0f);
    caster.faction = Faction::none;
    auto client = sw.tw.connect();
    Player& victim = sw.mage(client, "Aldara", 3.0f);
    int casts = 0;
    sw.tw.world().events().subscribe<SpellCast>([&](const SpellCast& e) {
        if (e.spell_id == 101 || e.spell_id == 102) ++casts;
    });
    TF_CHECK(!sw.spells().cast(caster, 101, victim.guid()));  // 3 tiles: out of melee range
    TF_CHECK(sw.spells().cast(caster, 102, victim.guid()));
    TF_CHECK_EQ(casts, 1);
    TF_CHECK(sw.spells().has_aura(victim, 102));
}

// The costs of doc 06 are a part of the base mana: Intellect and gear give more
// casts, they do not make them dearer. With the real systems and data.
TF_TEST(spells_cost_is_a_part_of_the_base_mana) {
    test::TestWorld tw({"*"});
    auto client = tw.connect();
    Player& priest = tw.spawn_player(client, {.class_id = 5});  // base mana 110, 190 with Intellect
    auto& stats = *tw.world().services().get<IUnitStats>();
    constexpr std::uint32_t kPrayer = 5001;  // 18 %
    tw.world().services().get<ISpells>()->learn_spell(priest, kPrayer);
    TF_CHECK_EQ(stats.max_power(priest), 190u);
    TF_CHECK_EQ(stats.power(priest), 190u);
    client.send(Opcode::CMSG_CAST_SPELL, [&](ByteBuffer& b) {
        b.write_u32(1);
        b.write_u32(kPrayer);
        b.write_u64(priest.guid().raw);
        b.write_f32(0.0f);
        b.write_f32(0.0f);
    });
    for (int i = 0; i < 80 && stats.power(priest) == 190u; ++i) tw.tick();
    TF_CHECK_EQ(stats.power(priest), 190u - 19u);
}
