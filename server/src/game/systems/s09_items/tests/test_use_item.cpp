// CMSG_USE_ITEM (docs/sistemas/09-objetos.md, "Usar un objeto" and test cases
// 12, 13 and 17), with every system and the real content.
#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s06_spells.hpp"
#include "game/core/contracts/s09_items.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/core/contracts/s11_trade.hpp"
#include "game/core/game_events.hpp"
#include "tests/support/test_world.hpp"
#include "tests/tf_test.hpp"

#include <memory>
#include <optional>
#include <string>

using namespace tf;
using namespace std::chrono_literals;

namespace {

constexpr std::uint32_t kBadge = 1, kBread = 300, kWater = 302, kHealing = 304, kVigour = 305, kBandage = 307, kOre = 401;
constexpr std::uint32_t kBreadSpell = 100, kHealingSpell = 120;

struct Answer {
    std::uint32_t request_id = 0;
    std::uint8_t result = 0xFF, reason = 0xFF;
    bool operator==(const Answer&) const = default;
};

constexpr auto code(UseItemResult r) { return static_cast<std::uint8_t>(r); }
constexpr auto code(SpellFailReason r) { return static_cast<std::uint8_t>(r); }

struct Slot {
    std::uint8_t container = 0, slot = 0;
    std::uint64_t guid = 0;
};

struct UseWorld {
    test::TestWorld tw{{"*"}};
    test::FakeClient client = tw.connect();
    Player* player = nullptr;
    std::uint32_t next_request = 1;

    explicit UseWorld(std::uint8_t level = 10) {
        tw.tick();
        test::PlayerSpec spec;
        spec.name = "Aldara";
        spec.class_id = 7;
        spec.level = level;
        player = &tw.spawn_player(client, spec);
        tw.world().events().publish(PlayerEnteredWorld{player->guid(), true});
        tw.tick();
    }
    IInventory& bags() { return *tw.world().services().get<IInventory>(); }
    IUnitStats& stats() { return *tw.world().services().get<IUnitStats>(); }
    ISpells& spells() { return *tw.world().services().get<ISpells>(); }
    IItems& items() { return *tw.world().services().get<IItems>(); }

    // Puts them in the bags and says where the first stack is.
    Slot give(std::uint32_t entry, std::uint32_t count) {
        TF_CHECK(bags().add_item(*player, entry, count).ok);
        return find(entry);
    }
    Slot find(std::uint32_t entry) {
        for (int slot = 21; slot < 37; ++slot) {
            const auto guid = bags().stored_item_guid(*player, 0, static_cast<std::uint8_t>(slot));
            const auto* item = items().instance(*player, guid);
            if (item && item->entry == entry) return {0, static_cast<std::uint8_t>(slot), guid};
        }
        return {};
    }
    std::optional<Answer> answer() {
        auto packet = client.expect(Opcode::SMSG_USE_ITEM_RESULT);
        if (!packet) return std::nullopt;
        Answer a;
        a.request_id = packet->payload.read_u32().value_or(0);
        a.result = packet->payload.read_u8().value_or(0xFF);
        a.reason = packet->payload.read_u8().value_or(0xFF);
        return a;
    }
    // One request, and its answer (0xFF if there is none).
    Answer use(Slot at, std::uint32_t request_id = 0, ObjectGuid target = {}) {
        send(at, request_id, target);
        tw.tick();
        return answer().value_or(Answer{});
    }
    void send(Slot at, std::uint32_t request_id = 0, ObjectGuid target = {}) {
        if (request_id == 0) request_id = next_request;
        next_request = request_id + 1;
        client.send(Opcode::CMSG_USE_ITEM, [&](ByteBuffer& b) {
            b.write_u32(request_id);
            b.write_u8(at.container);
            b.write_u8(at.slot);
            b.write_u64(at.guid);
            b.write_u64(target.raw);
            b.write_u8(0);
        });
    }
    int saved_count(std::uint64_t guid) {
        auto row = tw.characters_db().prepare("SELECT COALESCE(SUM(count), 0) FROM character_inventory WHERE item_guid = ?1");
        row.bind(1, static_cast<std::int64_t>(guid));
        row.step();
        return static_cast<int>(row.column_int(0));
    }
    void wound() { stats().set_health(*player, 1); }
};

}  // namespace

TF_TEST(use_item_potion_heals_and_spends_one_unit) {
    UseWorld w;
    const Slot potion = w.give(kHealing, 3);
    w.wound();
    const auto got = w.use(potion);
    TF_CHECK_EQ(int(got.result), int(code(UseItemResult::USE_ITEM_OK)));
    TF_CHECK(w.stats().health(*w.player) > 20);
    TF_CHECK_EQ(w.bags().count_item(*w.player, kHealing), 2u);
    const auto* left = w.items().instance(*w.player, potion.guid);
    TF_CHECK(left && left->count == 2);
}

// Case 12, also after the shared cooldown is over: the answer is the old one.
TF_TEST(use_item_same_request_twice_spends_one_use) {
    UseWorld w;
    const Slot bandage = w.give(kBandage, 3);
    const auto first = w.use(bandage, 40);
    TF_CHECK_EQ(int(first.result), int(code(UseItemResult::USE_ITEM_OK)));
    w.tw.advance(61s, 1s);
    w.client.take_received();
    TF_CHECK(w.use(bandage, 40) == first);
    TF_CHECK_EQ(w.bags().count_item(*w.player, kBandage), 2u);
    TF_CHECK_EQ(int(w.use(bandage, 41).result), int(code(UseItemResult::USE_ITEM_OK)));  // a new one does spend
    TF_CHECK_EQ(w.bags().count_item(*w.player, kBandage), 1u);
}

// Case 13.
TF_TEST(use_item_last_unit_disappears_with_its_ledger_row) {
    UseWorld w;
    const Slot potion = w.give(kHealing, 1);
    w.wound();
    // Two different requests in the same tick: there is only one potion.
    w.send(potion);
    w.send(potion);
    w.tw.tick();
    TF_CHECK_EQ(int(w.answer().value_or(Answer{}).result), int(code(UseItemResult::USE_ITEM_OK)));
    TF_CHECK_EQ(int(w.answer().value_or(Answer{}).result), int(code(UseItemResult::USE_ITEM_NOT_FOUND)));
    TF_CHECK_EQ(w.bags().count_item(*w.player, kHealing), 0u);
    TF_CHECK(w.items().instance(*w.player, potion.guid) == nullptr);
    auto q = w.tw.characters_db().prepare("SELECT COUNT(*) FROM item_ledger WHERE item_guid = ?1 AND event = 'DESTROY'");
    q.bind(1, static_cast<std::int64_t>(potion.guid));
    q.step();
    TF_CHECK_EQ(q.column_int(0), 1);
    auto used = w.tw.characters_db().prepare("SELECT COUNT(*) FROM item_ledger WHERE item_guid = ?1 AND reason = 'USE'");
    used.bind(1, static_cast<std::int64_t>(potion.guid));
    used.step();
    TF_CHECK_EQ(used.column_int(0), 1);
}

TF_TEST(use_item_rejects_what_is_not_there_or_not_yours) {
    UseWorld w;
    auto other_client = w.tw.connect();
    test::PlayerSpec spec;
    spec.name = "Bruno";
    spec.account_id = 2;
    Player& other = w.tw.spawn_player(other_client, spec);
    TF_CHECK(w.bags().add_item(other, kHealing, 1).ok);
    std::uint64_t stolen = 0;
    for (int slot = 21; slot < 37 && stolen == 0; ++slot) {
        const auto guid = w.bags().stored_item_guid(other, 0, static_cast<std::uint8_t>(slot));
        const auto* item = w.items().instance(other, guid);
        if (item && item->entry == kHealing) stolen = guid;
    }
    TF_CHECK(stolen != 0);

    const Slot potion = w.give(kHealing, 2);
    const auto not_found = int(code(UseItemResult::USE_ITEM_NOT_FOUND));
    TF_CHECK_EQ(int(w.use({potion.container, potion.slot, stolen}).result), not_found);          // someone else's
    TF_CHECK_EQ(int(w.use({potion.container, potion.slot, potion.guid + 999}).result), not_found);  // case 17
    TF_CHECK_EQ(int(w.use({0, 36, potion.guid}).result), not_found);                              // not in that slot
    TF_CHECK_EQ(int(w.use({9, 200, potion.guid}).result), not_found);                             // no such place
    TF_CHECK_EQ(w.bags().count_item(*w.player, kHealing), 2u);
    TF_CHECK_EQ(w.bags().count_item(other, kHealing), 1u);
}

TF_TEST(use_item_rejects_without_effect_or_requirements) {
    UseWorld w(1);
    TF_CHECK_EQ(int(w.use(w.give(kOre, 1)).result), int(code(UseItemResult::USE_ITEM_NO_EFFECT)));
    const Slot high = w.give(4720, 1);  // level 15
    TF_CHECK_EQ(int(w.use(high).result), int(code(UseItemResult::USE_ITEM_REQUIREMENTS)));
    TF_CHECK_EQ(w.bags().count_item(*w.player, 4720), 1u);
}

TF_TEST(use_item_potions_share_their_cooldown_and_a_refused_one_is_not_spent) {
    UseWorld w;
    const Slot healing = w.give(kHealing, 2), vigour = w.give(kVigour, 2);
    TF_CHECK_EQ(int(w.use(healing).result), int(code(UseItemResult::USE_ITEM_OK)));
    const auto refused = w.use(vigour);
    TF_CHECK_EQ(int(refused.result), int(code(UseItemResult::USE_ITEM_CAST_FAILED)));
    TF_CHECK_EQ(int(refused.reason), int(code(SpellFailReason::SPELL_FAILED_ON_COOLDOWN)));
    TF_CHECK_EQ(w.bags().count_item(*w.player, kVigour), 2u);
    for (std::uint32_t i = 0; i < 12; ++i) {  // 23 closes a session that says nothing
        w.client.send(Opcode::CMSG_PING, [&](ByteBuffer& b) { b.write_u32(i); });
        w.tw.advance(10100ms, 100ms);
    }
    TF_CHECK_EQ(int(w.use(vigour).result), int(code(UseItemResult::USE_ITEM_OK)));
}

TF_TEST(use_item_dead_players_use_nothing) {
    UseWorld w;
    const Slot potion = w.give(kHealing, 1);
    w.stats().set_health(*w.player, 0);
    const auto got = w.use(potion);
    TF_CHECK_EQ(int(got.result), int(code(UseItemResult::USE_ITEM_CAST_FAILED)));
    TF_CHECK_EQ(int(got.reason), int(code(SpellFailReason::SPELL_FAILED_CASTER_DEAD)));
    TF_CHECK_EQ(w.bags().count_item(*w.player, kHealing), 1u);
}

TF_TEST(use_item_food_sits_you_down_and_ends_when_you_move) {
    UseWorld w;
    const Slot bread = w.give(kBread, 2);
    w.wound();
    TF_CHECK_EQ(int(w.use(bread).result), int(code(UseItemResult::USE_ITEM_OK)));
    TF_CHECK(w.stats().is_sitting(*w.player));
    TF_CHECK(w.spells().has_aura(*w.player, kBreadSpell));
    const auto before = w.stats().health(*w.player);
    w.tw.advance(4s);
    TF_CHECK(w.stats().health(*w.player) > before);

    const Position from = w.player->position;
    Position to = from;
    to.x += 0.2f;
    w.player->position = to;
    w.tw.world().events().publish(EntityMoved{w.player->guid(), from, to});
    w.tw.tick();
    TF_CHECK(!w.spells().has_aura(*w.player, kBreadSpell));
    TF_CHECK_EQ(w.bags().count_item(*w.player, kBread), 1u);  // what was eaten is gone
}

TF_TEST(use_item_food_ends_when_standing_up_or_hurt_and_not_in_combat) {
    UseWorld w;
    const Slot bread = w.give(kBread, 4);
    TF_CHECK_EQ(int(w.use(bread).result), int(code(UseItemResult::USE_ITEM_OK)));
    w.stats().stand_up(*w.player);
    w.tw.tick();
    TF_CHECK(!w.spells().has_aura(*w.player, kBreadSpell));

    TF_CHECK_EQ(int(w.use(bread).result), int(code(UseItemResult::USE_ITEM_OK)));
    // Eating and drinking at once, as in every inn.
    TF_CHECK_EQ(int(w.use(w.give(kWater, 1)).result), int(code(UseItemResult::USE_ITEM_OK)));
    TF_CHECK(w.spells().has_aura(*w.player, kBreadSpell));
    TF_CHECK(w.spells().has_aura(*w.player, 110));
    w.tw.world().services().get<ICombat>()->deal_damage(*w.player, *w.player, 1, DamageSchool::physical, 0);
    w.tw.tick();
    TF_CHECK(!w.spells().has_aura(*w.player, kBreadSpell));
    TF_CHECK(!w.spells().has_aura(*w.player, 110));

    const auto refused = w.use(bread);  // that blow put us in combat
    TF_CHECK_EQ(int(refused.reason), int(code(SpellFailReason::SPELL_FAILED_IN_COMBAT)));
    TF_CHECK_EQ(w.bags().count_item(*w.player, kBread), 2u);
}

TF_TEST(use_item_drink_gives_mana_and_never_rage) {
    test::TestWorld tw({"*"});
    tw.tick();
    auto& stats = *tw.world().services().get<IUnitStats>();
    auto& spells = *tw.world().services().get<ISpells>();
    auto gained = [&](std::uint8_t class_id, const char* name) {
        auto client = tw.connect();
        test::PlayerSpec spec;
        spec.name = name;
        spec.class_id = class_id;
        spec.level = 10;
        Player& p = tw.spawn_player(client, spec);
        stats.modify_power(p, -static_cast<std::int32_t>(stats.power(p)));
        TF_CHECK(!spells.try_cast(p, 110, {}));
        tw.advance(3100ms);
        return stats.power(p);
    };
    TF_CHECK(gained(7, "Maga") > 10u);
    TF_CHECK_EQ(gained(1, "Guerrero"), 0u);  // rage
}

TF_TEST(use_item_put_in_a_trade_is_locked) {
    struct FakeTrade final : ITrade {
        std::uint32_t locked = 0;
        bool is_trading(const Player&) const override { return locked > 0; }
        std::uint32_t locked_count(const Player&, std::uint32_t) const override { return locked; }
        void cancel_trade(Player&) override {}
    };
    UseWorld w;
    auto trade = std::make_shared<FakeTrade>();
    w.tw.world().services().provide<ITrade>(trade);
    const Slot potion = w.give(kHealing, 2);
    trade->locked = 2;
    TF_CHECK_EQ(int(w.use(potion).result), int(code(UseItemResult::USE_ITEM_LOCKED)));
    trade->locked = 1;  // the other one is free
    TF_CHECK_EQ(int(w.use(potion).result), int(code(UseItemResult::USE_ITEM_OK)));
}

TF_TEST(use_item_badge_starts_the_journey_and_is_kept) {
    UseWorld w;
    Slot badge = w.find(kBadge);
    if (badge.guid == 0) badge = w.give(kBadge, 1);
    w.client.take_received();
    TF_CHECK_EQ(int(w.use(badge).result), int(code(UseItemResult::USE_ITEM_OK)));
    TF_CHECK_EQ(w.client.count(Opcode::SMSG_HEARTHSTONE_RESULT), 1u);
    TF_CHECK_EQ(w.bags().count_item(*w.player, kBadge), 1u);
}

TF_TEST(use_item_flood_and_malformed_requests) {
    UseWorld w;
    const Slot ore = w.give(kOre, 1);
    for (int i = 0; i < 12; ++i) w.send(ore);
    w.tw.tick();
    int limited = 0;
    while (auto a = w.answer()) limited += a->reason == code(SpellFailReason::SPELL_FAILED_RATE_LIMITED) && a->result == code(UseItemResult::USE_ITEM_CAST_FAILED);
    TF_CHECK_EQ(limited, 7);  // Items.UseRateLimit = 5
    w.tw.advance(1s);
    w.client.send(Opcode::CMSG_USE_ITEM, [](ByteBuffer& b) { b.write_u32(99); });
    w.tw.tick();
    TF_CHECK_EQ(w.client.count(Opcode::SMSG_USE_ITEM_RESULT), 0u);
}

// Every item of the game that says it can be used does something.
TF_TEST(use_item_every_effect_of_the_catalog_can_be_cast) {
    UseWorld w(60);
    int usable = 0;
    for (std::uint32_t entry = 1; entry < 20000; ++entry) {
        const auto* info = w.items().info(entry);
        if (!info || info->use_effect_id == 0 || entry == kBadge) continue;
        ++usable;
        w.tw.advance(121s, 121s);  // cooldowns
        TF_CHECK(!w.spells().try_cast(*w.player, info->use_effect_id, {}));
    }
    TF_CHECK(usable >= 40);
}

// The character is saved right after: a crash cannot give back what was spent.
TF_TEST(use_item_saves_the_character_after_spending) {
    UseWorld w;
    const Slot potion = w.give(kHealing, 3), bread = w.give(kBread, 1);
    w.tw.world().characters().save(*w.player);
    TF_CHECK_EQ(w.saved_count(potion.guid), 3);
    TF_CHECK_EQ(int(w.use(potion).result), int(code(UseItemResult::USE_ITEM_OK)));
    TF_CHECK_EQ(int(w.use(bread).result), int(code(UseItemResult::USE_ITEM_OK)));
    w.tw.tick();
    TF_CHECK_EQ(w.saved_count(potion.guid), 2);
    TF_CHECK_EQ(w.saved_count(bread.guid), 0);
}

// The server dies after spending one of a stack and before saving: everything
// goes back to how it was, with the same count in the bags and in the instance.
TF_TEST(use_item_part_of_a_stack_spent_before_a_crash_goes_back_whole) {
    for (const std::uint32_t size : {2u, 3u}) {
        UseWorld w;
        const Slot bread = w.give(kBread, size);
        w.tw.world().characters().save(*w.player);
        TF_CHECK(w.items().use_charge(*w.player, bread.guid));

        Player copy(w.player->guid());
        w.tw.world().characters().load(copy.guid(), [&](bool ok, std::vector<CharacterPart::Apply> applies) {
            TF_CHECK(ok);
            for (auto& apply : applies) apply(copy);
        });
        TF_CHECK_EQ(w.bags().count_item(copy, kBread), size);
        const ItemInstance* instance = w.items().instance(copy, bread.guid);
        TF_CHECK(instance != nullptr);
        if (instance) TF_CHECK_EQ(instance->count, size);
    }
}

// The same when stacks are merged, split or taken away: the bags of the last save
// come back whole, and everything in them can be used.
TF_TEST(use_item_moved_before_a_crash_can_still_be_used) {
    for (const std::uint32_t taken : {1u, 3u}) {
        UseWorld w;
        const Slot potion = w.give(kHealing, 3);
        w.tw.world().characters().save(*w.player);
        TF_CHECK(w.bags().remove_item(*w.player, kHealing, taken));

        Player copy(w.player->guid());
        w.tw.world().characters().load(copy.guid(), [&](bool ok, std::vector<CharacterPart::Apply> applies) {
            TF_CHECK(ok);
            for (auto& apply : applies) apply(copy);
        });
        TF_CHECK_EQ(w.bags().count_item(copy, kHealing), 3u);
        const ItemInstance* instance = w.items().instance(copy, potion.guid);
        TF_CHECK(instance != nullptr);
        if (instance) TF_CHECK_EQ(instance->count, 3u);
    }
}

// The server dies after spending the last unit and before saving: the bags in the
// database still have it. It does not come back, not even as something useless.
TF_TEST(use_item_spent_before_a_crash_is_not_in_the_bags) {
    UseWorld w;
    const Slot potion = w.give(kHealing, 1), bread = w.give(kBread, 2);
    w.tw.world().characters().save(*w.player);
    TF_CHECK(w.items().use_charge(*w.player, potion.guid));

    Player copy(w.player->guid());
    w.tw.world().characters().load(copy.guid(), [&](bool ok, std::vector<CharacterPart::Apply> applies) {
        TF_CHECK(ok);
        for (auto& apply : applies) apply(copy);
    });
    TF_CHECK_EQ(w.bags().stored_item_guid(copy, potion.container, potion.slot), 0u);
    TF_CHECK_EQ(w.bags().count_item(copy, kHealing), 0u);
    TF_CHECK_EQ(w.bags().count_item(copy, kBread), 2u);
    TF_CHECK(w.items().instance(copy, bread.guid) != nullptr);
}
