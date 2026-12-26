// Loot in a group (docs/sistemas/12-botin.md, R16-R27): the four methods, the
// rolls and what happens when somebody leaves, says nothing or has no room.
#include "game/systems/s12_loot/tests/s12_fakes.hpp"

#include <algorithm>
#include <deque>
#include <random>

using namespace tf;
using namespace tf::test;
using namespace tf::test::s12;
using std::chrono::milliseconds;
using std::chrono::seconds;

namespace {

constexpr std::uint32_t kParty = 1;
constexpr std::uint32_t kPartyTable = 9100;
constexpr std::uint32_t kJunk = 601, kSword = 7001, kGem = 7002;  // common x2, rare and worn, uncommon and not worn

struct Member {
    FakeClient client;
    ObjectGuid guid;
};

struct StartRoll {
    std::uint32_t roll_id = 0, loot_id = 0;
    int slot = 0;
    std::uint32_t entry = 0, count = 0, timeout_ms = 0;
    bool can_need = false;
};

struct Won {
    std::uint32_t roll_id = 0;
    std::uint64_t winner = 0;
    LootRollChoice choice{};
    int number = 0;
    bool by_mail = false;
};

// A party next to a wolf that drops two junk, a sword, a gem and 101 coins.
struct Party {
    Fixture f;
    std::shared_ptr<FakeSocial> social = std::make_shared<FakeSocial>();
    std::shared_ptr<FakeItems> items = std::make_shared<FakeItems>();
    std::shared_ptr<FakeMail> mail = std::make_shared<FakeMail>();
    std::deque<Member> members;

    explicit Party(LootMethod method, int size = 3) {
        auto& services = f.tw.world().services();
        services.provide<ISocial>(social);
        services.provide<IItems>(items);
        services.provide<IMail>(mail);
        items->add(kSword, ItemQuality::rare, 13);
        items->add(kGem, ItemQuality::uncommon, 0);
        social->method = method;
        TF_CHECK_EQ(f.service().tables().add_file(nlohmann::json::parse(R"({ "tables": [ { "loot_id": 9100, "entries": [
            { "item": 601, "chance": 100000, "min": 2, "max": 2 },
            { "item": 7001, "chance": 100000 },
            { "item": 7002, "chance": 100000 },
            { "item": 950, "chance": 100000, "quest": 77 } ] } ] })"), "party"), std::string());
        f.creatures->infos[kWolfEntry].loot_id = kPartyTable;
        f.creatures->infos[kWolfEntry].money_min = f.creatures->infos[kWolfEntry].money_max = 101;
        for (int i = 0; i < size; ++i) join();
    }

    Member& join(Position at = {0, 11.0f, 10.0f}, bool in_group = true) {
        Member m{f.tw.connect(), {}};
        PlayerSpec spec;
        spec.name = "Miembro" + std::string(1, static_cast<char>('a' + members.size()));
        spec.position = at;
        spec.account_id = static_cast<std::uint32_t>(10 + members.size());
        m.guid = f.tw.spawn_player(m.client, spec).guid();
        if (in_group) social->group_of[m.guid.raw] = kParty;
        members.push_back(m);
        return members.back();
    }
    FakeClient& client(int i) { return members[static_cast<std::size_t>(i)].client; }
    ObjectGuid guid(int i) { return members[static_cast<std::size_t>(i)].guid; }
    Player& player(int i) { return *f.tw.world().find_player(guid(i)); }

    ObjectGuid kill() {
        auto& wolf = f.add_wolf();
        f.kill(wolf, &player(0));
        return wolf.guid();
    }
    LootResponse open(int i, ObjectGuid corpse) {
        while (client(i).expect(Opcode::SMSG_LOOT_RESPONSE)) {}
        client(i).send(Opcode::CMSG_LOOT, [&](ByteBuffer& b) { b.write_u64(corpse.raw); });
        f.tw.tick();
        return read_response(first(client(i), Opcode::SMSG_LOOT_RESPONSE));
    }
    // LOOT_OK if nothing was refused.
    LootResult take(int i, std::uint32_t loot_id, int slot) {
        while (client(i).expect(Opcode::SMSG_LOOT_ACTION_FAILED)) {}
        client(i).send(Opcode::CMSG_AUTOSTORE_LOOT_ITEM, [&](ByteBuffer& b) {
            b.write_u32(1);
            b.write_u32(loot_id);
            b.write_u8(static_cast<std::uint8_t>(slot));
        });
        f.tw.tick();
        auto failed = client(i).expect(Opcode::SMSG_LOOT_ACTION_FAILED);
        return failed ? failed_result(std::move(*failed)) : LootResult::LOOT_OK;
    }
    void release(int i, std::uint32_t loot_id) {
        client(i).send(Opcode::CMSG_LOOT_RELEASE, [&](ByteBuffer& b) { b.write_u32(loot_id); });
        f.tw.tick();
    }
    void choose(int i, std::uint32_t roll_id, LootRollChoice choice) {
        client(i).send(Opcode::CMSG_LOOT_ROLL, [&](ByteBuffer& b) {
            b.write_u32(roll_id);
            b.write_u8(static_cast<std::uint8_t>(choice));
        });
        f.tw.tick();
    }
    LootResult give(int i, std::uint32_t loot_id, int slot, ObjectGuid target) {
        while (client(i).expect(Opcode::SMSG_LOOT_ACTION_FAILED)) {}
        client(i).send(Opcode::CMSG_LOOT_MASTER_GIVE, [&](ByteBuffer& b) {
            b.write_u32(1);
            b.write_u32(loot_id);
            b.write_u8(static_cast<std::uint8_t>(slot));
            b.write_u64(target.raw);
        });
        f.tw.tick();
        auto failed = client(i).expect(Opcode::SMSG_LOOT_ACTION_FAILED);
        return failed ? failed_result(std::move(*failed)) : LootResult::LOOT_OK;
    }
    std::vector<StartRoll> rolls(int i) {
        std::vector<StartRoll> out;
        while (auto packet = client(i).expect(Opcode::SMSG_LOOT_START_ROLL)) {
            auto& in = packet->payload;
            StartRoll r;
            r.roll_id = in.read_u32().value_or(0);
            r.loot_id = in.read_u32().value_or(0);
            r.slot = in.read_u8().value_or(255);
            r.entry = in.read_u32().value_or(0);
            r.count = in.read_u32().value_or(0);
            r.timeout_ms = in.read_u32().value_or(0);
            r.can_need = in.read_u8().value_or(0) == 1;
            out.push_back(r);
        }
        return out;
    }
    std::optional<Won> won(int i) {
        auto packet = client(i).expect(Opcode::SMSG_LOOT_ROLL_WON);
        if (!packet) return std::nullopt;
        auto& in = packet->payload;
        Won w;
        w.roll_id = in.read_u32().value_or(0);
        w.winner = in.read_u64().value_or(0);
        w.choice = static_cast<LootRollChoice>(in.read_u8().value_or(255));
        w.number = in.read_u8().value_or(0);
        w.by_mail = in.read_u8().value_or(0) == 1;
        return w;
    }
    // Leaves the game as 02 does it.
    void leave_world(int i) {
        f.tw.world().events().publish(PlayerLeavingWorld{guid(i)});
        f.tw.world().remove_player(guid(i));
    }
    // It enters again, with a new session and the same character.
    void come_back(int i) {
        members[static_cast<std::size_t>(i)].client = f.tw.connect();
        auto player = std::make_unique<Player>(guid(i));
        player->name = "Vuelve";
        player->position = {0, 11.0f, 10.0f};
        player->session_id = client(i).session().id();
        client(i).session().set_player_guid(guid(i).raw);
        client(i).session().set_state(SessionState::in_world);
        f.tw.world().add_player(std::move(player));
        f.tw.world().events().publish(PlayerEnteredWorld{guid(i), false});
    }
    std::uint32_t in_bags(int i, std::uint32_t item) {
        auto bag = f.inventory->bags.find(guid(i).raw);
        if (bag == f.inventory->bags.end()) return 0;
        auto it = bag->second.find(item);
        return it == bag->second.end() ? 0 : it->second;
    }
    std::uint32_t in_all_bags(std::uint32_t item) {
        std::uint32_t total = 0;
        for (int i = 0; i < static_cast<int>(members.size()); ++i) total += in_bags(i, item);
        return total;
    }
    std::uint32_t in_mail(std::uint32_t item, ObjectGuid who = {}) {
        std::uint32_t total = 0;
        for (const auto& letter : mail->letters) {
            if (!who.empty() && letter.receiver != who) continue;
            for (const auto& a : letter.items) total += a.item_entry == item ? a.count : 0;
        }
        return total;
    }
};

const StartRoll* roll_of(const std::vector<StartRoll>& rolls, std::uint32_t entry) {
    auto it = std::find_if(rolls.begin(), rolls.end(), [&](const StartRoll& r) { return r.entry == entry; });
    return it == rolls.end() ? nullptr : &*it;
}

bool sees(const LootResponse& window, std::uint32_t entry) {
    return std::any_of(window.items.begin(), window.items.end(), [&](const auto& item) { return item.entry == entry; });
}

constexpr auto kNeed = LootRollChoice::LOOT_ROLL_NEED;
constexpr auto kGreed = LootRollChoice::LOOT_ROLL_GREED;
constexpr auto kPass = LootRollChoice::LOOT_ROLL_PASS;

}  // namespace

// ------------------------------------------------------------- the modes ---

TF_TEST(loot_group_free_anyone_takes_anything_and_nothing_is_rolled) {  // R18
    Party p(LootMethod::LOOT_FREE);
    const auto corpse = p.kill();
    const auto window = p.open(1, corpse);
    TF_CHECK(window.result == LootResult::LOOT_OK);
    TF_CHECK_EQ(window.items.size(), std::size_t(3));
    TF_CHECK(p.rolls(1).empty());
    TF_CHECK(p.open(2, corpse).result == LootResult::LOOT_OK);
    TF_CHECK(p.take(1, window.loot_id, 1) == LootResult::LOOT_OK);
    TF_CHECK(p.take(2, window.loot_id, 1) == LootResult::LOOT_ALREADY_TAKEN);
    TF_CHECK_EQ(p.in_bags(1, kSword), 1u);
    TF_CHECK_EQ(p.in_all_bags(kSword), 1u);
}

TF_TEST(loot_group_round_robin_corpses_go_to_each_member_in_turn) {  // R19, case 15
    Party p(LootMethod::LOOT_ROUND_ROBIN, 4);
    p.social->threshold = 4;  // nothing here is epic: no rolls
    for (int corpse_number = 0; corpse_number < 8; ++corpse_number) {
        const auto corpse = p.kill();
        for (int i = 0; i < 4; ++i) {
            const auto result = p.open(i, corpse).result;
            TF_CHECK(result == (i == corpse_number % 4 ? LootResult::LOOT_OK : LootResult::LOOT_NO_RIGHTS));
            TF_CHECK_EQ(p.f.service().is_lootable_by(corpse, p.player(i)), i == corpse_number % 4);
        }
    }
}

TF_TEST(loot_group_round_robin_skips_who_is_far_and_rolls_what_is_good) {
    Party p(LootMethod::LOOT_ROUND_ROBIN);
    p.player(0).position.x = 60.0f;  // 50 tiles away: neither its turn nor its roll
    const auto corpse = p.kill();
    const auto window = p.open(1, corpse);
    TF_CHECK(window.result == LootResult::LOOT_OK);
    TF_CHECK(sees(window, kJunk) && sees(window, kSword) && sees(window, kGem));
    TF_CHECK_EQ(p.rolls(1).size(), std::size_t(2));
    TF_CHECK_EQ(p.rolls(2).size(), std::size_t(2));
    TF_CHECK(p.rolls(0).empty());
    const auto other = p.open(2, corpse);  // it sees what is rolled, not the junk of whose turn it is
    TF_CHECK(other.result == LootResult::LOOT_OK);
    TF_CHECK(!sees(other, kJunk) && sees(other, kSword));
    TF_CHECK(p.take(2, window.loot_id, 0) == LootResult::LOOT_NO_RIGHTS);
    TF_CHECK(p.take(1, window.loot_id, 1) == LootResult::LOOT_ROLLING);
    TF_CHECK(p.take(1, window.loot_id, 0) == LootResult::LOOT_OK);
    TF_CHECK_EQ(p.in_bags(1, kJunk), 2u);
    TF_CHECK_EQ(p.in_all_bags(kSword), 0u);
}

TF_TEST(loot_group_what_the_turn_leaves_is_for_everybody) {
    Party p(LootMethod::LOOT_NEED_GREED);
    p.social->threshold = 4;
    const auto corpse = p.kill();
    const auto window = p.open(0, corpse);
    TF_CHECK(!p.f.service().is_lootable_by(corpse, p.player(1)));
    p.client(1).take_received();
    p.release(0, window.loot_id);
    TF_CHECK(p.client(1).count(Opcode::SMSG_LOOT_AVAILABLE) == 1);
    TF_CHECK(p.open(1, corpse).items.size() == 3);
    TF_CHECK(p.take(1, window.loot_id, 0) == LootResult::LOOT_OK);

    const auto second = p.kill();  // the turn of member 1, that leaves the game
    TF_CHECK(!p.f.service().is_lootable_by(second, p.player(2)));
    p.leave_world(1);
    p.f.tw.tick();
    TF_CHECK(p.f.service().is_lootable_by(second, p.player(2)));
}

TF_TEST(loot_group_who_is_looking_sees_what_the_turn_leaves) {
    Party p(LootMethod::LOOT_NEED_GREED);
    const auto corpse = p.kill();
    const auto window = p.open(0, corpse);
    TF_CHECK(!sees(p.open(1, corpse), kJunk));
    p.release(0, window.loot_id);
    TF_CHECK(sees(read_response(first(p.client(1), Opcode::SMSG_LOOT_RESPONSE)), kJunk));

    const auto second = p.kill();  // the turn of member 1, that leaves the game
    TF_CHECK(!sees(p.open(2, second), kJunk));
    p.leave_world(1);
    p.f.tw.tick();
    TF_CHECK(sees(read_response(first(p.client(2), Opcode::SMSG_LOOT_RESPONSE)), kJunk));
}

TF_TEST(loot_group_that_breaks_up_before_the_kill_still_rolls) {
    Party p(LootMethod::LOOT_FREE, 2);
    auto& wolf = p.f.add_wolf();
    p.social->group_of.clear();
    const std::vector<ObjectGuid> group{p.guid(0), p.guid(1)};
    CreatureKilled killed{wolf.guid(), wolf.entry, wolf.level, p.guid(0), p.guid(0)};
    killed.tapped_group = kParty;
    killed.tapped_members = group;
    p.f.tw.world().events().publish(killed);
    p.open(0, wolf.guid());
    TF_CHECK_EQ(p.rolls(1).size(), std::size_t(2));
}

TF_TEST(loot_group_need_beats_greed_and_greed_beats_nothing) {  // R20-R23, case 11
    Party p(LootMethod::LOOT_NEED_GREED);
    const auto corpse = p.kill();
    p.open(0, corpse);
    const auto rolls = p.rolls(0);
    TF_CHECK_EQ(rolls.size(), std::size_t(2));
    const auto* sword = roll_of(rolls, kSword);
    const auto* gem = roll_of(rolls, kGem);
    TF_CHECK(sword && gem);
    if (!sword || !gem) return;
    TF_CHECK_EQ(sword->timeout_ms, 60'000u);
    p.choose(0, sword->roll_id, kGreed);
    p.choose(1, sword->roll_id, kGreed);
    TF_CHECK(!p.won(0));
    p.choose(2, sword->roll_id, kNeed);
    for (int i = 0; i < 3; ++i) {  // everybody hears the same
        const auto result = p.won(i);
        TF_CHECK(result && result->roll_id == sword->roll_id && result->winner == p.guid(2).raw);
        if (result) TF_CHECK(result->choice == kNeed && result->number >= 1 && result->number <= 100 && !result->by_mail);
    }
    TF_CHECK_EQ(p.in_bags(2, kSword), 1u);
    p.choose(0, gem->roll_id, kPass);
    p.choose(1, gem->roll_id, kGreed);
    p.choose(2, gem->roll_id, kPass);
    TF_CHECK_EQ(p.in_bags(1, kGem), 1u);
    TF_CHECK_EQ(p.in_all_bags(kGem) + p.in_all_bags(kSword), 2u);
}

TF_TEST(loot_group_master_gives_what_is_good_and_the_rest_goes_in_turn) {  // R26-R27, case 14
    Party p(LootMethod::LOOT_MASTER);
    p.social->master = p.guid(1);
    const auto corpse = p.kill();  // the turn of member 0
    auto& late = p.join();         // joined after the death
    const auto late_guid = late.guid;

    const auto turn = p.open(0, corpse);
    TF_CHECK(sees(turn, kJunk) && !sees(turn, kSword));
    TF_CHECK(p.open(2, corpse).result == LootResult::LOOT_NO_RIGHTS);
    p.client(1).take_received();
    const auto window = p.open(1, corpse);
    TF_CHECK(sees(window, kSword) && sees(window, kGem) && !sees(window, kJunk));
    TF_CHECK(p.rolls(0).empty() && p.rolls(1).empty());
    auto list = first(p.client(1), Opcode::SMSG_LOOT_MASTER_LIST);
    TF_CHECK_EQ(list.payload.read_u32().value_or(0), window.loot_id);
    TF_CHECK_EQ(static_cast<int>(list.payload.read_u8().value_or(0)), 2);
    TF_CHECK_EQ(static_cast<int>(list.payload.read_u8().value_or(0)), 3);

    TF_CHECK(p.take(1, window.loot_id, 1) == LootResult::LOOT_NO_RIGHTS);  // not even to itself without giving it
    TF_CHECK(p.give(0, window.loot_id, 1, p.guid(0)) == LootResult::LOOT_NO_RIGHTS);
    TF_CHECK(p.give(1, window.loot_id, 1, late_guid) == LootResult::LOOT_BAD_TARGET);
    TF_CHECK(p.give(1, window.loot_id, 0, p.guid(2)) == LootResult::LOOT_NO_RIGHTS);  // junk is not its to give
    TF_CHECK(p.give(1, window.loot_id, 200, p.guid(2)) == LootResult::LOOT_FAILED);
    p.f.inventory->capacity[p.guid(2).raw] = 0;
    TF_CHECK(p.give(1, window.loot_id, 1, p.guid(2)) == LootResult::LOOT_INV_FULL);
    p.f.inventory->capacity[p.guid(2).raw] = 10;
    p.player(2).position.x = 60.0f;
    TF_CHECK(p.give(1, window.loot_id, 1, p.guid(2)) == LootResult::LOOT_BAD_TARGET);
    p.player(2).position.x = 11.0f;
    TF_CHECK(p.give(1, window.loot_id, 1, p.guid(2)) == LootResult::LOOT_OK);
    TF_CHECK(p.give(1, window.loot_id, 1, p.guid(0)) == LootResult::LOOT_ALREADY_TAKEN);
    TF_CHECK_EQ(p.in_bags(2, kSword), 1u);
    TF_CHECK_EQ(p.in_all_bags(kSword), 1u);
}

TF_TEST(loot_group_without_its_master_what_is_left_is_rolled) {
    for (const bool leaves_group : {true, false}) {
        Party p(LootMethod::LOOT_MASTER);
        p.social->master = p.guid(1);
        const auto corpse = p.kill();
        p.open(0, corpse);
        if (leaves_group) p.social->group_of.erase(p.guid(1).raw);
        else p.leave_world(1);
        p.f.tw.tick();
        // Member 0 is looking at the corpse: the rolls start at once.
        TF_CHECK_EQ(p.rolls(0).size(), std::size_t(2));
        TF_CHECK_EQ(p.rolls(2).size(), std::size_t(2));
    }
}

TF_TEST(loot_group_changing_the_method_only_affects_the_next_corpses) {  // R17
    Party p(LootMethod::LOOT_FREE);
    const auto before = p.kill();
    p.social->method = LootMethod::LOOT_NEED_GREED;
    const auto after = p.kill();
    p.open(1, before);
    TF_CHECK(p.rolls(1).empty());
    p.open(1, after);
    TF_CHECK_EQ(p.rolls(1).size(), std::size_t(2));
}

TF_TEST(loot_group_alone_with_the_corpse_everything_is_its_own) {
    Party p(LootMethod::LOOT_NEED_GREED);
    p.player(1).position.x = p.player(2).position.x = 60.0f;
    const auto window = p.open(0, p.kill());
    TF_CHECK(p.rolls(0).empty());
    for (int slot = 0; slot < 3; ++slot) TF_CHECK(p.take(0, window.loot_id, slot) == LootResult::LOOT_OK);
}

TF_TEST(loot_group_quest_items_are_for_whoever_has_the_quest) {
    Party p(LootMethod::LOOT_NEED_GREED);
    auto quests = std::make_shared<FakeQuests>();
    quests->active.insert(77);
    p.f.tw.world().services().provide<IQuests>(quests);
    const auto corpse = p.kill();  // the turn of member 0
    const auto window = p.open(2, corpse);
    TF_CHECK(sees(window, 950) && !sees(window, kJunk));
    TF_CHECK(p.take(2, window.loot_id, 3) == LootResult::LOOT_OK);
    TF_CHECK_EQ(p.in_bags(2, 950), 1u);
}

// ---------------------------------------------------------------- rolls ---

TF_TEST(loot_group_free_does_not_give_the_quest_item_to_who_has_no_quest) {  // R27b
    struct OnlyOne final : IQuests {
        ObjectGuid who;
        bool is_quest_complete(const Player&, std::uint32_t) const override { return false; }
        bool has_quest(const Player& player, std::uint32_t quest) const override { return quest == 77 && player.guid() == who; }
    };
    Party p(LootMethod::LOOT_FREE);
    auto quests = std::make_shared<OnlyOne>();
    quests->who = p.guid(0);
    p.f.tw.world().services().provide<IQuests>(quests);
    const auto corpse = p.kill();
    const auto window = p.open(1, corpse);
    TF_CHECK(!sees(window, 950));
    p.client(1).send(Opcode::CMSG_AUTOLOOT_ALL, [&](ByteBuffer& b) { b.write_u32(window.loot_id); });
    p.f.tw.tick();
    TF_CHECK_EQ(p.in_bags(1, kSword), 1u);
    TF_CHECK_EQ(p.in_bags(1, 950), 0u);
    TF_CHECK(!p.f.service().is_lootable_by(corpse, p.player(1)));
    TF_CHECK(sees(p.open(0, corpse), 950));
    TF_CHECK(p.take(0, window.loot_id, 3) == LootResult::LOOT_OK);
}

TF_TEST(loot_group_master_needs_the_window_open_and_a_whole_message) {
    Party p(LootMethod::LOOT_MASTER);
    p.social->master = p.guid(0);
    const auto corpse = p.kill();
    const auto loot_id = p.f.service().loot_of(corpse)->loot_id;
    TF_CHECK(p.give(0, loot_id, 1, p.guid(1)) == LootResult::LOOT_NOT_OPEN);
    p.open(0, corpse);
    TF_CHECK(p.give(0, loot_id + 50, 1, p.guid(1)) == LootResult::LOOT_NOT_OPEN);
    p.client(0).send(Opcode::CMSG_LOOT_MASTER_GIVE, [&](ByteBuffer& b) { b.write_u32(1); });
    p.f.tw.tick();
    TF_CHECK_EQ(p.in_all_bags(kSword), 0u);
}

TF_TEST(loot_group_roll_need_only_with_what_one_can_wear) {  // R22, case 10
    Party p(LootMethod::LOOT_NEED_GREED);
    p.items->cannot_use.insert({p.guid(0).raw, kSword});
    p.items->cannot_use.insert({p.guid(0).raw, kGem});  // nobody wears a gem: everybody may need it
    p.open(0, p.kill());
    const auto mine = p.rolls(0);
    const auto theirs = p.rolls(1);
    TF_CHECK(roll_of(mine, kSword) && !roll_of(mine, kSword)->can_need);
    TF_CHECK(roll_of(mine, kGem) && roll_of(mine, kGem)->can_need);
    TF_CHECK(roll_of(theirs, kSword) && roll_of(theirs, kSword)->can_need);
    const auto roll = roll_of(mine, kSword)->roll_id;
    p.choose(0, roll, kNeed);  // a cheater: nobody hears it and it may still choose
    TF_CHECK_EQ(p.client(1).count(Opcode::SMSG_LOOT_ROLL), std::size_t(0));
    p.choose(0, roll, kGreed);
    TF_CHECK_EQ(p.client(1).count(Opcode::SMSG_LOOT_ROLL), std::size_t(1));
}

TF_TEST(loot_group_roll_one_choice_each_and_only_who_was_there) {
    Party p(LootMethod::LOOT_NEED_GREED);
    const auto corpse = p.kill();
    p.join();  // member 3, after the death
    p.open(0, corpse);
    TF_CHECK(p.rolls(3).empty());
    const auto roll = roll_of(p.rolls(0), kSword)->roll_id;
    p.choose(3, roll, kNeed);
    p.choose(0, roll + 100, kNeed);  // no such roll
    p.client(0).send(Opcode::CMSG_LOOT_ROLL, [&](ByteBuffer& b) {
        b.write_u32(roll);
        b.write_u8(9);  // no such choice
    });
    p.client(0).send(Opcode::CMSG_LOOT_ROLL, [&](ByteBuffer& b) { b.write_u32(roll); });  // cut short
    p.f.tw.tick();
    p.choose(0, roll, kPass);
    p.choose(0, roll, kNeed);  // it had already passed
    p.choose(1, roll, kGreed);
    p.choose(2, roll, kPass);
    const auto result = p.won(0);
    TF_CHECK(result && result->winner == p.guid(1).raw);
    p.choose(2, roll, kNeed);  // closed
    TF_CHECK_EQ(p.in_all_bags(kSword), 1u);
}

TF_TEST(loot_group_roll_the_highest_number_wins_and_ties_are_repeated) {  // R23
    bool tie_seen = false;
    for (int attempt = 0; attempt < 400 && !tie_seen; ++attempt) {
        Party p(LootMethod::LOOT_NEED_GREED, 5);
        p.open(0, p.kill());
        const auto roll = roll_of(p.rolls(0), kSword)->roll_id;
        for (int i = 0; i < 5; ++i) p.choose(i, roll, kNeed);
        std::map<std::uint64_t, std::vector<int>> numbers;
        while (auto packet = p.client(0).expect(Opcode::SMSG_LOOT_ROLL)) {
            packet->payload.read_u32();
            const auto who = packet->payload.read_u64().value_or(0);
            packet->payload.read_u8();
            if (const int number = packet->payload.read_u8().value_or(0); number > 0) numbers[who].push_back(number);
        }
        TF_CHECK_EQ(numbers.size(), std::size_t(5));
        const auto result = p.won(0);
        TF_CHECK(result.has_value());
        if (!result) return;
        // Round by round, like the server: the best of each round go to the next.
        std::vector<std::uint64_t> best;
        for (const auto& [who, list] : numbers) best.push_back(who);
        for (std::size_t round = 0; best.size() > 1; ++round) {
            int top = 0;
            for (auto who : best) {
                TF_CHECK(numbers[who].size() > round);
                if (numbers[who].size() <= round) return;
                top = std::max(top, numbers[who][round]);
            }
            std::erase_if(best, [&](auto who) { return numbers[who][round] != top; });
            tie_seen = tie_seen || best.size() > 1;
        }
        TF_CHECK_EQ(best.front(), result->winner);
        TF_CHECK_EQ(numbers[best.front()].back(), result->number);
        TF_CHECK_EQ(p.in_all_bags(kSword), 1u);
    }
    TF_CHECK(tie_seen);
}

TF_TEST(loot_group_roll_nobody_answers_and_it_goes_back_to_the_turn) {  // R21, R24, case 12
    Party p(LootMethod::LOOT_NEED_GREED);
    const auto corpse = p.kill();
    const auto window = p.open(0, corpse);
    p.open(1, corpse);
    p.f.tw.advance(milliseconds(59'000), milliseconds(500));
    TF_CHECK_EQ(p.client(1).count(Opcode::SMSG_LOOT_ALL_PASSED), std::size_t(0));
    p.f.tw.advance(milliseconds(1'500), milliseconds(500));
    TF_CHECK_EQ(p.client(1).count(Opcode::SMSG_LOOT_ALL_PASSED), std::size_t(2));
    TF_CHECK(p.take(1, window.loot_id, 1) == LootResult::LOOT_NO_RIGHTS);
    TF_CHECK(p.take(0, window.loot_id, 1) == LootResult::LOOT_OK);
    TF_CHECK_EQ(p.in_bags(0, kSword), 1u);
}

TF_TEST(loot_group_roll_who_does_not_answer_passes) {
    Party p(LootMethod::LOOT_NEED_GREED);
    p.open(0, p.kill());
    const auto roll = roll_of(p.rolls(0), kSword)->roll_id;
    p.choose(2, roll, kGreed);
    p.f.tw.advance(seconds(61), milliseconds(500));
    TF_CHECK_EQ(p.in_bags(2, kSword), 1u);
}

TF_TEST(loot_group_roll_full_bags_get_a_letter) {  // R25, case 13
    Party p(LootMethod::LOOT_NEED_GREED);
    p.f.inventory->capacity[p.guid(1).raw] = 0;
    p.open(0, p.kill());
    const auto roll = roll_of(p.rolls(0), kSword)->roll_id;
    p.choose(0, roll, kPass);
    p.choose(2, roll, kPass);
    p.choose(1, roll, kNeed);
    const auto result = p.won(1);
    TF_CHECK(result && result->by_mail);
    TF_CHECK_EQ(p.in_mail(kSword, p.guid(1)), 1u);
    TF_CHECK_EQ(p.in_all_bags(kSword), 0u);
}

TF_TEST(loot_group_roll_who_disconnects_can_come_back_and_choose) {
    Party p(LootMethod::LOOT_NEED_GREED);
    p.open(0, p.kill());
    const auto roll = roll_of(p.rolls(0), kSword)->roll_id;
    p.choose(0, roll, kGreed);
    p.choose(2, roll, kGreed);
    p.leave_world(1);
    p.f.tw.advance(seconds(20), milliseconds(500));
    p.come_back(1);
    const auto again = p.rolls(1);
    TF_CHECK_EQ(again.size(), std::size_t(2));
    const auto* sword = roll_of(again, kSword);
    TF_CHECK(sword && sword->roll_id == roll && sword->timeout_ms <= 41'000 && sword->timeout_ms >= 38'000);
    p.choose(1, roll, kNeed);
    TF_CHECK_EQ(p.in_bags(1, kSword), 1u);
}

// Its body stayed in the world (02, R42-R43): the client is new and knows nothing.
TF_TEST(loot_group_roll_the_same_body_hears_the_open_rolls_again) {
    Party p(LootMethod::LOOT_NEED_GREED);
    const auto corpse = p.kill();
    p.open(0, corpse);
    const auto roll = roll_of(p.rolls(1), kSword)->roll_id;
    p.choose(1, roll, kGreed);
    p.client(1).take_received();
    p.f.tw.world().events().publish(PlayerEnteredWorld{p.guid(1), false, true});
    const auto again = p.rolls(1);
    TF_CHECK_EQ(again.size(), std::size_t(1));  // it had chosen for the sword
    TF_CHECK(roll_of(again, kGem) != nullptr);
    TF_CHECK_EQ(p.client(1).count(Opcode::SMSG_LOOT_AVAILABLE), std::size_t(1));
}

TF_TEST(loot_group_roll_won_by_who_is_gone_arrives_by_mail) {
    Party p(LootMethod::LOOT_NEED_GREED);
    p.open(0, p.kill());
    const auto roll = roll_of(p.rolls(0), kSword)->roll_id;
    p.choose(1, roll, kNeed);
    p.leave_world(1);
    p.choose(0, roll, kGreed);
    p.choose(2, roll, kGreed);
    const auto result = p.won(0);
    TF_CHECK(result && result->winner == p.guid(1).raw && result->by_mail);
    TF_CHECK_EQ(p.in_mail(kSword, p.guid(1)), 1u);
    TF_CHECK_EQ(p.in_all_bags(kSword), 0u);
}

// Nobody can throw another one out to keep its prize (R27).
TF_TEST(loot_group_roll_who_leaves_the_group_keeps_its_right) {
    Party p(LootMethod::LOOT_NEED_GREED);
    p.open(0, p.kill());
    const auto roll = roll_of(p.rolls(0), kSword)->roll_id;
    p.social->group_of.erase(p.guid(1).raw);
    p.f.tw.world().events().publish(GroupChanged{kParty});
    p.choose(0, roll, kGreed);
    p.choose(2, roll, kGreed);
    p.choose(1, roll, kNeed);
    TF_CHECK_EQ(p.in_bags(1, kSword), 1u);
}

TF_TEST(loot_group_roll_without_mail_the_prize_waits_for_its_winner) {
    Party p(LootMethod::LOOT_NEED_GREED);
    p.mail->works = false;
    const auto corpse = p.kill();
    p.open(0, corpse);
    const auto roll = roll_of(p.rolls(0), kSword)->roll_id;
    p.choose(1, roll, kNeed);
    p.leave_world(1);
    p.choose(0, roll, kGreed);
    p.choose(2, roll, kGreed);
    const auto window = p.open(0, corpse);
    TF_CHECK(!sees(window, kSword));
    TF_CHECK(p.take(0, window.loot_id, 1) == LootResult::LOOT_NO_RIGHTS);
    p.come_back(1);
    p.f.tw.tick();
    TF_CHECK_EQ(p.in_bags(1, kSword), 1u);  // it is given as soon as it can be
    TF_CHECK_EQ(p.in_all_bags(kSword), 1u);
}

TF_TEST(loot_group_roll_keeps_the_corpse_until_it_ends) {  // R10
    Party p(LootMethod::LOOT_NEED_GREED);
    const auto corpse = p.kill();
    p.f.tw.advance(milliseconds(p.f.service().config().corpse_ms - 10'000), milliseconds(1'000));
    p.open(0, corpse);
    const auto roll = roll_of(p.rolls(0), kSword)->roll_id;
    p.f.tw.advance(seconds(20), milliseconds(500));
    TF_CHECK(p.f.cleared.empty());
    p.choose(1, roll, kNeed);
    TF_CHECK(p.f.service().holds_corpse(corpse));
    p.f.tw.advance(seconds(45), milliseconds(500));
    TF_CHECK_EQ(p.in_bags(1, kSword), 1u);
    TF_CHECK(p.f.cleared.empty());  // and there is time to take what nobody wanted
    TF_CHECK(p.f.service().holds_corpse(corpse));
    p.f.tw.advance(seconds(60), milliseconds(500));
    TF_CHECK_EQ(p.f.cleared.size(), std::size_t(1));
    TF_CHECK(!p.f.service().holds_corpse(corpse));
    TF_CHECK(p.f.service().loot_of(corpse) == nullptr);
}

TF_TEST(loot_group_a_prize_that_waits_is_sent_when_the_corpse_expires) {
    Party p(LootMethod::LOOT_NEED_GREED);
    p.mail->works = false;
    p.open(0, p.kill());
    const auto roll = roll_of(p.rolls(0), kSword)->roll_id;
    p.choose(2, roll, kNeed);
    p.leave_world(2);
    p.choose(0, roll, kGreed);
    p.choose(1, roll, kGreed);
    TF_CHECK_EQ(p.in_all_bags(kSword) + p.in_mail(kSword), 0u);
    p.mail->works = true;
    p.f.tw.advance(milliseconds(p.f.service().config().corpse_ms + 1'000), milliseconds(1'000));
    TF_CHECK_EQ(p.in_mail(kSword, p.guid(2)), 1u);
}

// ---------------------------------------------------------------- money ---

TF_TEST(loot_group_money_is_shared_by_those_who_are_near) {  // R16, case 9
    Party p(LootMethod::LOOT_FREE, 4);
    p.player(3).position.x = 60.0f;                  // 50 tiles
    p.f.death->dead.insert(p.guid(2).raw);           // the dead have their share
    const auto window = p.open(1, p.kill());
    p.client(1).send(Opcode::CMSG_LOOT_MONEY, [&](ByteBuffer& b) {
        b.write_u32(1);
        b.write_u32(window.loot_id);
    });
    p.f.tw.tick();
    TF_CHECK_EQ(p.f.money->money(p.player(0)), std::uint64_t(33));
    TF_CHECK_EQ(p.f.money->money(p.player(1)), std::uint64_t(35));
    TF_CHECK_EQ(p.f.money->money(p.player(2)), std::uint64_t(33));
    TF_CHECK_EQ(p.f.money->money(p.player(3)), std::uint64_t(0));
    auto notify = first(p.client(0), Opcode::SMSG_LOOT_MONEY_NOTIFY);
    TF_CHECK_EQ(notify.payload.read_u32().value_or(0), 33u);
    TF_CHECK_EQ(static_cast<int>(notify.payload.read_u8().value_or(0)), 1);
}

// -------------------------------------------------------- nothing is lost ---

// Whatever they do, in whatever order: what fell is in a bag, in a letter or
// still on the corpse, once.
TF_TEST(loot_group_nothing_is_lost_or_duplicated) {
    std::mt19937 random(1347);
    const auto pick = [&](int n) { return static_cast<int>(random() % static_cast<unsigned>(n)); };
    constexpr LootMethod kMethods[] = {LootMethod::LOOT_FREE, LootMethod::LOOT_ROUND_ROBIN, LootMethod::LOOT_MASTER, LootMethod::LOOT_NEED_GREED};
    for (int game = 0; game < 200; ++game) {
        Party p(kMethods[game % 4], 2 + pick(4));
        const int size = static_cast<int>(p.members.size());
        p.social->master = p.guid(pick(size));
        for (int i = 0; i < size; ++i) p.f.inventory->capacity[p.guid(i).raw] = static_cast<std::uint32_t>(pick(5));
        std::vector<bool> here(static_cast<std::size_t>(size), true);
        const auto corpse = p.kill();
        const auto loot_id = p.f.service().loot_of(corpse)->loot_id;
        const std::map<std::uint32_t, std::uint32_t> fell{{kJunk, 2}, {kSword, 1}, {kGem, 1}};
        const auto check = [&] {
            std::map<std::uint32_t, std::uint32_t> left;
            if (const auto* loot = p.f.service().loot_of(corpse)) {
                for (const auto& slot : loot->slots) {
                    if (slot.state != LootSlotState::LOOT_SLOT_TAKEN) left[slot.item_id] += slot.count;
                }
            }
            for (const auto& [item, count] : fell) TF_CHECK_EQ(p.in_all_bags(item) + p.in_mail(item) + left[item], count);
            std::uint64_t coins = 0;
            for (const auto& [who, amount] : p.f.money->wallet) coins += amount;
            const auto* loot = p.f.service().loot_of(corpse);
            TF_CHECK(coins == (loot && !loot->money_taken ? 0u : 101u));
        };
        for (int step = 0; step < 40 && p.f.service().loot_of(corpse); ++step) {
            const int who = pick(size);
            const auto at = static_cast<std::size_t>(who);
            const int what = pick(10);
            if (what == 0) {
                if (here[at]) p.leave_world(who);
                else p.come_back(who);
                here[at] = !here[at];
            } else if (what == 1) {
                p.social->group_of.erase(p.guid(who).raw);
            } else if (what == 2) {
                p.f.tw.advance(seconds(pick(40)), milliseconds(1'000));
            } else if (here[at]) {
                if (what == 3) p.release(who, loot_id);
                else if (what == 4) p.take(who, loot_id, pick(4));
                else if (what == 5) p.give(who, loot_id, pick(4), p.guid(pick(size)));
                else if (what == 6) p.client(who).send(Opcode::CMSG_AUTOLOOT_ALL, [&](ByteBuffer& b) { b.write_u32(loot_id); });
                else if (what == 7) p.open(who, corpse);
                else for (std::uint32_t roll = 1; roll <= 2; ++roll) p.choose(who, roll, static_cast<LootRollChoice>(pick(3)));
            }
            p.f.tw.tick();
            // After it expires, only what nobody won may be gone.
            if (p.f.service().loot_of(corpse) || p.f.cleared.empty() || !p.f.cleared.back().expired) check();
        }
        for (const auto& [item, count] : fell) TF_CHECK(p.in_all_bags(item) + p.in_mail(item) <= count);
    }
}
