// Choosing a Brecha and a side, and the supplies (R5-R10, cases 1, 10-12,
// 20 and 21 of docs/sistemas/18-brechas-y-jcj.md).
#include "game/systems/s18_breaches/tests/breach_fixture.hpp"

using namespace tf;
using namespace tf::test::s18;
using breaches::DruidMode;
using breaches::Side;
using R = BattleChoiceResult;

TF_TEST(s18_choose_defend_then_change_to_attack_the_front) {
    Fixture f;
    auto hero = f.spawn("Aldara", 10);
    TF_CHECK_EQ(f.choose(hero, kSealHome, Side::defense), Fixture::ok());
    TF_CHECK_EQ(f.db_int("SELECT brecha_id FROM battle_choice WHERE battle_id = 1"), static_cast<std::int64_t>(kSealHome));

    TF_CHECK_EQ(f.choose(hero, kVeilFront, Side::attack), Fixture::code(R::BATTLE_CHOICE_THROTTLED));  // 1 change / 10 s
    f.cooldown();
    TF_CHECK_EQ(f.choose(hero, kVeilFront, Side::attack), Fixture::ok());
    const auto* choice = f.battles().choice_of(hero.player->guid());
    TF_CHECK(choice && choice->brecha_id == kVeilFront && choice->side == Side::attack);
    TF_CHECK_EQ(f.db_int("SELECT brecha_id FROM battle_choice WHERE battle_id = 1"), static_cast<std::int64_t>(kVeilFront));
    TF_CHECK_EQ(f.db_int("SELECT side FROM battle_choice WHERE battle_id = 1"), 0);
}

TF_TEST(s18_choose_rejects_invalid_choices) {
    Fixture f;
    auto young = f.spawn("Joven", 9);
    TF_CHECK_EQ(f.choose(young, kSealHome, Side::defense), Fixture::code(R::BATTLE_CHOICE_LEVEL_TOO_LOW));

    auto hero = f.spawn("Aldara", 20);
    TF_CHECK_EQ(f.choose(hero, kVeilBehind, Side::attack), Fixture::code(R::BATTLE_CHOICE_INVALID_BRECHA));  // not on the front
    TF_CHECK_EQ(f.choose(hero, kVeilFront, Side::defense), Fixture::code(R::BATTLE_CHOICE_INVALID_BRECHA));  // not ours
    TF_CHECK_EQ(f.choose(hero, kSealHome, Side::attack), Fixture::code(R::BATTLE_CHOICE_INVALID_BRECHA));    // ours
    TF_CHECK_EQ(f.choose(hero, 999, Side::defense), Fixture::code(R::BATTLE_CHOICE_INVALID_BRECHA));

    f.zones->hidden_regions.insert(1697);  // region of kVeilFront
    TF_CHECK_EQ(f.choose(hero, kVeilFront, Side::attack), Fixture::code(R::BATTLE_CHOICE_NOT_DISCOVERED));
    TF_CHECK(f.battles().choice_of(hero.player->guid()) == nullptr);
    TF_CHECK_EQ(f.db_int("SELECT COUNT(*) FROM battle_choice"), 0);
}

TF_TEST(s18_choose_druid_must_pick_a_mode) {
    Fixture f;
    auto druid = f.spawn("Brigid", 20, Faction::seal, 9);
    TF_CHECK_EQ(f.choose(druid, kSealHome, Side::defense), Fixture::code(R::BATTLE_CHOICE_INVALID_MODE));
    TF_CHECK_EQ(f.choose(druid, kSealHome, Side::defense, {}, DruidMode::defense), Fixture::ok());
    TF_CHECK(f.battles().choice_of(druid.player->guid())->mode == DruidMode::defense);

    auto warrior = f.spawn("Bran", 20, Faction::seal, 1);  // the mode of other classes is ignored
    TF_CHECK_EQ(f.choose(warrior, kSealHome, Side::defense, {}, DruidMode::attack), Fixture::ok());
    TF_CHECK(f.battles().choice_of(warrior.player->guid())->mode == DruidMode::none);
}

TF_TEST(s18_choose_cancel_and_nothing_to_cancel) {
    Fixture f;
    auto hero = f.spawn("Aldara");
    TF_CHECK_EQ(f.cancel(hero), Fixture::code(R::BATTLE_CHOICE_NO_CHOICE));
    TF_CHECK_EQ(f.choose(hero, kSealHome, Side::defense), Fixture::ok());
    f.cooldown();
    TF_CHECK_EQ(f.cancel(hero), Fixture::code(R::BATTLE_CHOICE_CANCELLED));
    TF_CHECK(f.battles().choice_of(hero.player->guid()) == nullptr);
    TF_CHECK_EQ(f.db_int("SELECT COUNT(*) FROM battle_choice"), 0);
}

TF_TEST(s18_supplies_are_locked_returned_and_validated) {
    Fixture f;
    auto hero = f.spawn("Aldara");
    auto& inv = *f.inventory;
    auto& p = *hero.player;
    inv.add_item(p, 18001, 1, false);  // siege oil (attack)
    inv.add_item(p, 18003, 1, false);  // linen bandages (medicine)
    inv.add_item(p, 18004, 1, false);  // bark ointment (medicine)
    inv.add_item(p, 18006, 1, false);  // veil banner: not for the seal

    // Case 12: two of the same group.
    TF_CHECK_EQ(f.choose(hero, kVeilFront, Side::attack, {18003, 18004}), Fixture::code(R::BATTLE_CHOICE_INVALID_SUPPLY));
    TF_CHECK_EQ(f.choose(hero, kVeilFront, Side::attack, {18006}), Fixture::code(R::BATTLE_CHOICE_INVALID_SUPPLY));  // faction
    TF_CHECK_EQ(f.choose(hero, kSealHome, Side::defense, {18001}), Fixture::code(R::BATTLE_CHOICE_INVALID_SUPPLY));  // side
    TF_CHECK_EQ(f.choose(hero, kVeilFront, Side::attack, {18002}), Fixture::code(R::BATTLE_CHOICE_INVALID_SUPPLY));  // case 20: not in bags
    TF_CHECK_EQ(f.choose(hero, kVeilFront, Side::attack, {12345}), Fixture::code(R::BATTLE_CHOICE_INVALID_SUPPLY));  // not a supply
    TF_CHECK_EQ(inv.count_item(p, 18001), 1u);  // nothing moved by rejected choices

    // Valid: the supplies leave the bags (so they cannot be sold or traded, case 21).
    TF_CHECK_EQ(f.choose(hero, kVeilFront, Side::attack, {18001, 18003}), Fixture::ok());
    TF_CHECK_EQ(inv.count_item(p, 18001), 0u);
    TF_CHECK_EQ(inv.count_item(p, 18003), 0u);
    TF_CHECK_EQ(f.db_int("SELECT COUNT(*) FROM battle_supply WHERE status = 'locked'"), 2);

    // Changing the choice swaps them; keeping one that is already locked is fine.
    f.cooldown();
    TF_CHECK_EQ(f.choose(hero, kVeilFront, Side::attack, {18001, 18004}), Fixture::ok());
    TF_CHECK_EQ(inv.count_item(p, 18003), 1u);
    TF_CHECK_EQ(inv.count_item(p, 18004), 0u);
    TF_CHECK_EQ(inv.count_item(p, 18001), 0u);

    // Cancelling gives everything back.
    f.cooldown();
    TF_CHECK_EQ(f.cancel(hero), Fixture::code(R::BATTLE_CHOICE_CANCELLED));
    TF_CHECK_EQ(inv.count_item(p, 18001), 1u);
    TF_CHECK_EQ(inv.count_item(p, 18004), 1u);
    TF_CHECK_EQ(f.db_int("SELECT COUNT(*) FROM battle_supply"), 0);
}

// S55 of odd/tasks/calidad-del-juego.md: with the real bags and items, every
// supply can be carried (the other tests use a fake inventory).
TF_TEST(s18_every_supply_is_an_item_that_fits_in_the_bags) {
    tf::test::TestWorld tw({"s09_items", "s10_inventory", "s18_breaches"});
    TF_CHECK(tw.installed_ok());
    auto client = tw.connect();
    Player& player = tw.spawn_player(client);
    auto* inventory = tw.world().services().get<IInventory>();
    const auto supplies = tw.world().content().load("s18_breaches/supplies.json");
    TF_CHECK(inventory && supplies);
    if (!inventory || !supplies) return;
    for (const auto& s : supplies->at("supplies")) {
        const auto item = s.at("item_id").get<std::uint32_t>();
        TF_CHECK(inventory->add_item(player, item, 1, false).ok);
        TF_CHECK_EQ(inventory->count_item(player, item), 1u);
    }
}
