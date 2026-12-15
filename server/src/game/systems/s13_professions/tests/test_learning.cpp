// Learning, ranks and unlearning (13 R1-R7) through the opcodes.
#include "game/systems/s13_professions/tests/s13_fixture.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::s13;
using namespace tf::s13::test;

TF_TEST(professions_learn_apprentice_at_a_trainer_pays_and_gives_starting_recipes) {
    Fixture f;
    const auto before = f.money->copper;
    TF_CHECK_EQ(f.learn(kMining), code(ProfessionResult::PROF_OK));
    TF_CHECK_EQ(f.professions->skill(*f.player, kMining), std::uint16_t{1});
    TF_CHECK_EQ(f.state().professions[kMining].max_skill, std::uint16_t{75});
    TF_CHECK(f.professions->knows_recipe(*f.player, 101));  // smelt copper: START
    TF_CHECK_EQ(before - f.money->copper, 10u);
    TF_CHECK(f.money->reasons.back() == MoneyReason::training);
    auto update = f.client.expect(Opcode::SMSG_SKILL_UPDATE);
    TF_CHECK(update.has_value());
    if (update) {
        TF_CHECK_EQ(update->payload.read_u32().value_or(0), kMining);
        TF_CHECK_EQ(update->payload.read_u16().value_or(0), std::uint16_t{1});
        TF_CHECK_EQ(update->payload.read_u16().value_or(0), std::uint16_t{75});
    }
}

TF_TEST(professions_learn_at_most_two_primary_professions) {
    Fixture f;
    TF_CHECK_EQ(f.learn(kMining), code(ProfessionResult::PROF_OK));
    TF_CHECK_EQ(f.learn(kAlchemy), code(ProfessionResult::PROF_OK));
    TF_CHECK_EQ(f.learn(kBlacksmithing), code(ProfessionResult::PROF_TOO_MANY));  // case 1
    TF_CHECK_EQ(f.professions->skill(*f.player, kBlacksmithing), std::uint16_t{0});
}

TF_TEST(professions_learn_rejects_later_versions_far_trainers_and_low_levels) {
    tf::test::PlayerSpec low = default_spec();
    low.level = 1;
    Fixture f(low);
    TF_CHECK_EQ(f.learn(kSkinning, f.trainers[kMining]), code(ProfessionResult::PROF_NOT_AVAILABLE));  // case 25
    TF_CHECK_EQ(f.learn(kAlchemy, f.trainers[kMining]), code(ProfessionResult::PROF_NO_TRAINER));     // wrong trainer
    TF_CHECK_EQ(f.learn(kAlchemy), code(ProfessionResult::PROF_LEVEL_TOO_LOW));  // crafting needs level 5
    TF_CHECK_EQ(f.learn(kMining), code(ProfessionResult::PROF_OK));              // gathering: level 1

    f.player->position.x += 10.0f;  // R3: more than 4 tiles
    TF_CHECK_EQ(f.learn(kHerbalism), code(ProfessionResult::PROF_NO_TRAINER));
    f.money->copper = 0;
    f.player->position.x -= 10.0f;
    TF_CHECK_EQ(f.learn(kHerbalism), code(ProfessionResult::PROF_NOT_ENOUGH_MONEY));
    TF_CHECK_EQ(f.learn(99), code(ProfessionResult::PROF_UNKNOWN));
}

TF_TEST(professions_learn_journeyman_needs_skill_50) {
    Fixture f;
    TF_CHECK_EQ(f.learn(kMining), code(ProfessionResult::PROF_OK));
    f.state().professions[kMining].skill = 49;
    TF_CHECK_EQ(f.learn(kMining), code(ProfessionResult::PROF_SKILL_TOO_LOW));  // case 2
    f.state().professions[kMining].skill = 50;
    const auto before = f.money->copper;
    TF_CHECK_EQ(f.learn(kMining), code(ProfessionResult::PROF_OK));
    TF_CHECK_EQ(f.state().professions[kMining].max_skill, std::uint16_t{150});
    TF_CHECK_EQ(f.state().professions[kMining].rank, std::uint8_t{2});
    TF_CHECK_EQ(before - f.money->copper, 500u);

    f.state().professions[kMining] = LearnedProfession{300, 300, 4, 0};
    TF_CHECK_EQ(f.learn(kMining), code(ProfessionResult::PROF_MAX_RANK));
}

TF_TEST(professions_learn_unlearn_wipes_skill_and_recipes) {
    Fixture f;
    TF_CHECK_EQ(f.learn(kBlacksmithing), code(ProfessionResult::PROF_OK));
    f.state().professions[kBlacksmithing].skill = 40;
    auto unlearn = [&](std::uint8_t confirm) {
        f.client.send(Opcode::CMSG_UNLEARN_PROFESSION, [&](ByteBuffer& b) {
            b.write_u32(kBlacksmithing);
            b.write_u8(confirm);
        });
        f.tw.tick();
        auto codes = f.results(Opcode::SMSG_LEARN_PROFESSION_RESULT);
        return codes.empty() ? 0xFF : codes.back();
    };
    TF_CHECK_EQ(unlearn(0), code(ProfessionResult::PROF_NOT_CONFIRMED));
    TF_CHECK_EQ(unlearn(1), code(ProfessionResult::PROF_OK));  // case 3
    TF_CHECK_EQ(f.professions->skill(*f.player, kBlacksmithing), std::uint16_t{0});
    TF_CHECK(!f.professions->knows_recipe(*f.player, 401));
    TF_CHECK_EQ(unlearn(1), code(ProfessionResult::PROF_NOT_LEARNED));

    TF_CHECK_EQ(f.learn(kBlacksmithing), code(ProfessionResult::PROF_OK));
    TF_CHECK_EQ(f.professions->skill(*f.player, kBlacksmithing), std::uint16_t{1});
    TF_CHECK(f.professions->knows_recipe(*f.player, 401));
}

TF_TEST(professions_learn_secondary_cannot_be_unlearned) {
    Fixture f;
    f.state().professions[11] = LearnedProfession{10, 75, 1, 0};  // cooking (v0.2), set directly
    f.client.send(Opcode::CMSG_UNLEARN_PROFESSION, [&](ByteBuffer& b) {
        b.write_u32(11);
        b.write_u8(1);
    });
    f.tw.tick();
    auto codes = f.results(Opcode::SMSG_LEARN_PROFESSION_RESULT);
    TF_CHECK(!codes.empty() && codes.back() == code(ProfessionResult::PROF_CANNOT_UNLEARN));  // case 4
    // Secondary professions do not count for the limit of 2 (R2).
    TF_CHECK_EQ(f.learn(kMining), code(ProfessionResult::PROF_OK));
    TF_CHECK_EQ(f.learn(kAlchemy), code(ProfessionResult::PROF_OK));
}

TF_TEST(professions_learn_recipe_from_trainer) {
    Fixture f;
    auto buy = [&](std::uint32_t recipe_id) {
        f.client.send(Opcode::CMSG_LEARN_RECIPE, [&](ByteBuffer& b) {
            b.write_u64(f.trainers[kBlacksmithing].raw);
            b.write_u32(recipe_id);
        });
        f.tw.tick();
        auto codes = f.results(Opcode::SMSG_LEARN_RECIPE_RESULT);
        return codes.empty() ? 0xFF : codes.back();
    };
    TF_CHECK_EQ(buy(402), code(ProfessionResult::PROF_NOT_LEARNED));
    TF_CHECK_EQ(f.learn(kBlacksmithing), code(ProfessionResult::PROF_OK));
    TF_CHECK_EQ(buy(402), code(ProfessionResult::PROF_SKILL_TOO_LOW));  // needs 15
    TF_CHECK_EQ(buy(401), code(ProfessionResult::PROF_NOT_AVAILABLE));  // START recipe, not sold
    f.state().professions[kBlacksmithing].skill = 15;
    const auto before = f.money->copper;
    TF_CHECK_EQ(buy(402), code(ProfessionResult::PROF_OK));
    TF_CHECK_EQ(before - f.money->copper, 100u);
    TF_CHECK(f.professions->knows_recipe(*f.player, 402));
    TF_CHECK_EQ(buy(402), code(ProfessionResult::PROF_ALREADY_KNOWN));  // R7
    TF_CHECK_EQ(buy(501), code(ProfessionResult::PROF_NOT_AVAILABLE));  // alchemy START recipe
}

TF_TEST(professions_learn_list_is_sent_on_entering_the_world) {
    Fixture f;
    TF_CHECK_EQ(f.learn(kMining), code(ProfessionResult::PROF_OK));
    f.client.take_received();
    f.tw.world().events().publish(PlayerEnteredWorld{f.player->guid(), false});
    auto list = f.client.expect(Opcode::SMSG_PROFESSIONS);
    TF_CHECK(list.has_value());
    if (!list) return;
    TF_CHECK_EQ(list->payload.read_u16().value_or(0), std::uint16_t{100});  // full Vigor
    TF_CHECK_EQ(list->payload.read_u16().value_or(0), std::uint16_t{100});
    TF_CHECK_EQ(list->payload.read_u8().value_or(0), std::uint8_t{1});
    TF_CHECK_EQ(list->payload.read_u32().value_or(0), kMining);
    TF_CHECK_EQ(list->payload.read_u16().value_or(0), std::uint16_t{1});
    TF_CHECK_EQ(list->payload.read_u16().value_or(0), std::uint16_t{75});
    TF_CHECK_EQ(list->payload.read_u8().value_or(0), std::uint8_t{1});
    TF_CHECK_EQ(list->payload.read_u8().value_or(0), std::uint8_t{1});  // one recipe
    TF_CHECK_EQ(list->payload.read_u32().value_or(0), 101u);
}

// S60 of odd/tasks/calidad-del-juego.md: the menu refuses them, a tampered client skips it.
TF_TEST(professions_a_trainer_that_does_not_attend_you_teaches_nothing) {
    Fixture f;
    TF_CHECK_EQ(f.learn(kBlacksmithing), code(ProfessionResult::PROF_OK));
    f.creatures->attends = false;
    const auto purse = f.money->copper;
    TF_CHECK_EQ(f.learn(kMining), code(ProfessionResult::PROF_NO_TRAINER));
    TF_CHECK_EQ(f.money->copper, purse);
}

// S55 of odd/tasks/calidad-del-juego.md: creature 106 is a profession trainer.
TF_TEST(professions_herbalist_of_the_seal_capital_teaches_herbalism) {
    Fixture f;
    auto creature = std::make_unique<Creature>(ObjectGuid::make(GuidType::creature, f.tw.world().next_counter(GuidType::creature)));
    creature->entry = 106;
    creature->position = Position{0, 13.0f, 11.0f, Facing::south};
    const ObjectGuid ines = f.tw.world().add_creature(std::move(creature)).guid();
    TF_CHECK_EQ(f.learn(kHerbalism, ines), code(ProfessionResult::PROF_OK));
    TF_CHECK_EQ(f.professions->skill(*f.player, kHerbalism), std::uint16_t{1});
    TF_CHECK_EQ(f.learn(kMining, ines), code(ProfessionResult::PROF_NO_TRAINER));
}
