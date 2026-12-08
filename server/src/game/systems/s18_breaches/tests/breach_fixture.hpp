// Shared test fixture for system 18: a TestWorld with s18_breaches, a fixed
// wall clock and fakes of the services of other systems (04, 10, 12, 14, 15, 17).
#pragma once

#include "game/core/contracts/s04_experience.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/core/contracts/s12_loot.hpp"
#include "game/core/contracts/s14_chat.hpp"
#include "game/core/contracts/s15_social.hpp"
#include "game/core/contracts/s17_zones.hpp"
#include "game/core/contracts/s18_breaches.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s18_breaches/battles.hpp"
#include "game/systems/s18_breaches/clock.hpp"
#include "tests/support/test_world.hpp"
#include "tests/tf_test.hpp"

#include <chrono>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <tuple>
#include <vector>

namespace tf::test::s18 {

// Unix seconds of a UTC date and time.
inline std::int64_t utc(int y, unsigned m, unsigned d, int hh, int mm = 0) {
    using namespace std::chrono;
    const sys_days date{year{y} / month{m} / std::chrono::day{d}};
    return date.time_since_epoch().count() * 86400 + hh * 3600 + mm * 60;
}

struct FakeInventory final : IInventory {
    std::map<std::pair<std::uint64_t, std::uint32_t>, std::uint32_t> items;
    float item_level = 0.0f;

    bool can_store(const Player&, std::uint32_t, std::uint32_t) const override { return true; }
    AddItemResult add_item(Player& p, std::uint32_t item, std::uint32_t count, bool) override {
        items[{p.guid().raw, item}] += count;
        return {true, count};
    }
    bool remove_item(Player& p, std::uint32_t item, std::uint32_t count) override {
        auto& have = items[{p.guid().raw, item}];
        if (have < count) return false;
        have -= count;
        return true;
    }
    std::uint32_t count_item(const Player& p, std::uint32_t item) const override {
        auto it = items.find({p.guid().raw, item});
        return it == items.end() ? 0 : it->second;
    }
    std::uint32_t free_slots(const Player&) const override { return 20; }
    std::uint32_t equipped_item(const Player&, std::uint8_t) const override { return 0; }
    float average_item_level(const Player&) const override { return item_level; }
};

struct FakeExperience final : IExperience {
    struct Grant { std::uint64_t player; std::uint32_t amount; XpSource source; std::uint32_t context; };
    std::vector<Grant> grants;
    std::uint32_t grant_xp(Player& p, std::uint32_t amount, XpSource source, std::uint32_t context) override {
        grants.push_back({p.guid().raw, amount, source, context});
        return amount;
    }
    std::uint32_t xp_for_next_level(std::uint8_t level) const override { return 1000u * level; }
    std::uint32_t creature_base_xp(std::uint8_t, std::uint8_t) const override { return 0; }
    std::uint8_t gray_level(std::uint8_t level) const override { return level > 10 ? static_cast<std::uint8_t>(level - 10) : 0; }
    std::uint8_t max_level() const override { return 60; }
};

struct FakeLoot final : ILoot {
    struct Grant { std::uint64_t player; std::vector<LootItem> items; };
    std::vector<Grant> grants;
    std::vector<LootItem> roll(std::uint32_t table, std::uint64_t) const override { return {{table * 10, 1}}; }
    void grant(Player& p, const std::vector<LootItem>& items, std::uint64_t) override { grants.push_back({p.guid().raw, items}); }
};

struct FakeChat final : IChat {
    std::vector<std::string> broadcasts;
    void send_system(Player&, std::string_view) override {}
    void broadcast_system(std::string_view text, Faction) override { broadcasts.emplace_back(text); }
    bool is_muted(const Player&) const override { return false; }
};

struct FakeZones final : IZones {
    std::set<std::uint32_t> hidden_regions;
    const ZoneInfo* zone_at(const Position&) const override { return nullptr; }
    bool is_rest_area(const Position&) const override { return false; }
    bool pvp_allowed(const Player&, const Player&) const override { return true; }
    bool teleport(Player&, const Position&) override { return true; }
    bool region_discovered(const Player&, std::uint32_t region) const override { return !hidden_regions.contains(region); }
};

struct FakeSocial final : ISocial {
    std::map<std::uint64_t, std::uint32_t> group_of;
    std::uint32_t group_id(const Player& p) const override {
        auto it = group_of.find(p.guid().raw);
        return it == group_of.end() ? 0 : it->second;
    }
    std::vector<ObjectGuid> group_members(std::uint32_t group) const override {
        std::vector<ObjectGuid> out;
        for (const auto& [guid, g] : group_of) {
            if (g == group) out.push_back(ObjectGuid{guid});
        }
        return out;
    }
    std::uint32_t guild_id(const Player&) const override { return 0; }
    bool is_ignoring(const Player&, const Player&) const override { return false; }
    bool are_friends(const Player&, const Player&) const override { return false; }
};

// Brechas of server/data/s18_breaches/brechas.json used by the tests.
constexpr std::uint32_t kSealHome = 1;     // seal, only borders seal
constexpr std::uint32_t kVeilFront = 8;    // veil, contested region: attackable by seal
constexpr std::uint32_t kVeilBehind = 6;   // veil, not on the seal front
constexpr std::uint32_t kSealFront = 7;    // seal, contested region

struct Fixture {
    explicit Fixture(std::int64_t start = utc(2027, 1, 15, 10), std::string config = "")
        : tw({"s18_breaches"}, std::move(config)) {
        clock = std::make_shared<breaches::FixedClock>(start);
        auto& services = tw.world().services();
        services.provide<breaches::IBreachClock>(clock);
        services.provide<IInventory>(inventory);
        services.provide<IExperience>(experience);
        services.provide<ILoot>(loot);
        services.provide<IChat>(chat);
        services.provide<IZones>(zones);
        services.provide<ISocial>(social);
        tw.world().events().subscribe<BreachBattleResolved>([this](const BreachBattleResolved& e) { resolved.push_back(e.battle_id); });
        tw.world().events().subscribe<PvpKillTradeSuspected>([this](const PvpKillTradeSuspected&) { ++trade_alerts; });
        tw.tick();  // first update: opens the cycle with the fake clock
    }

    breaches::BreachBattles& battles() { return *dynamic_cast<breaches::BreachBattles*>(tw.world().services().get<IBreaches>()); }
    IHonor& honor() { return *tw.world().services().get<IHonor>(); }

    // Moves the wall clock and runs one tick.
    void at(std::int64_t t) {
        clock->now = t;
        tw.tick();
    }

    struct Hero {
        FakeClient client;
        Player* player;
    };
    Hero spawn(const std::string& name, std::uint8_t level = 20, Faction faction = Faction::seal, std::uint8_t class_id = 3,
               std::uint8_t race_id = 1) {
        auto client = tw.connect();
        Player& p = tw.spawn_player(client, {.name = name, .race_id = race_id, .class_id = class_id, .level = level,
                                             .faction = faction, .account_id = next_account++});
        return {std::move(client), &p};
    }

    // Sends CMSG_BATTLE_CHOOSE, ticks and returns the result code (0xFF = no answer).
    std::uint8_t choose(Hero& hero, std::uint32_t brecha, breaches::Side side, std::vector<std::uint32_t> supplies = {},
                        breaches::DruidMode mode = breaches::DruidMode::none) {
        hero.client.send(Opcode::CMSG_BATTLE_CHOOSE, [&](ByteBuffer& b) {
            b.write_u32(brecha);
            b.write_u8(static_cast<std::uint8_t>(side));
            b.write_u8(static_cast<std::uint8_t>(mode));
            b.write_u8(static_cast<std::uint8_t>(supplies.size()));
            for (auto item : supplies) b.write_u32(item);
        });
        tw.tick();
        return last_choice_result(hero);
    }

    std::uint8_t cancel(Hero& hero) {
        hero.client.send(Opcode::CMSG_BATTLE_CANCEL_CHOICE);
        tw.tick();
        return last_choice_result(hero);
    }

    std::uint8_t last_choice_result(Hero& hero) {
        std::uint8_t result = 0xFF;
        while (auto packet = hero.client.expect(Opcode::SMSG_BATTLE_CHOICE_RESULT)) result = packet->payload.read_u8().value_or(0xFF);
        return result;
    }

    // Lets the choice cooldown pass (world clock, not the wall clock).
    void cooldown() { tw.advance(std::chrono::milliseconds(10'050), std::chrono::milliseconds(1'005)); }

    // Runs lock and bell of the current cycle.
    void run_battle() {
        const auto bell = battles().bell_at();
        at(bell - 300);
        at(bell);
    }

    std::int64_t db_int(const std::string& sql) {
        auto q = tw.characters_db().prepare(sql);
        return q.step() ? q.column_int(0) : -1;
    }

    static std::uint8_t ok() { return static_cast<std::uint8_t>(BattleChoiceResult::BATTLE_CHOICE_OK); }
    static std::uint8_t code(BattleChoiceResult r) { return static_cast<std::uint8_t>(r); }

    TestWorld tw;
    std::shared_ptr<breaches::FixedClock> clock;
    std::shared_ptr<FakeInventory> inventory = std::make_shared<FakeInventory>();
    std::shared_ptr<FakeExperience> experience = std::make_shared<FakeExperience>();
    std::shared_ptr<FakeLoot> loot = std::make_shared<FakeLoot>();
    std::shared_ptr<FakeChat> chat = std::make_shared<FakeChat>();
    std::shared_ptr<FakeZones> zones = std::make_shared<FakeZones>();
    std::shared_ptr<FakeSocial> social = std::make_shared<FakeSocial>();
    std::vector<std::uint64_t> resolved;
    int trade_alerts = 0;
    std::uint32_t next_account = 1;
};

}  // namespace tf::test::s18
