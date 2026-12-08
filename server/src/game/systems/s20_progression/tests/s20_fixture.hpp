// Fakes of the systems 20 talks to (social, commands) and a fixture: a
// TestWorld with s20_progression, the real content of data/s20_progression/
// and a clock set inside season 1 (2026-12-01 to 2027-01-26).
#pragma once

#include "common/packet.hpp"
#include "game/core/contracts/s15_social.hpp"
#include "game/core/contracts/s19_moderation.hpp"
#include "game/core/contracts/s20_progression.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s20_progression/leaderboards.hpp"
#include "game/systems/s20_progression/progression.hpp"
#include "tests/support/test_world.hpp"

#include <map>
#include <memory>
#include <string>
#include <vector>

namespace tf::s20::test {

class FakeSocial final : public ISocial {
public:
    std::map<std::uint64_t, std::uint32_t> guilds;  // player guid -> guild
    std::map<std::uint64_t, std::uint32_t> groups;
    std::uint32_t group_id(const Player& p) const override { return lookup(groups, p); }
    std::vector<ObjectGuid> group_members(std::uint32_t) const override { return {}; }
    std::uint32_t guild_id(const Player& p) const override { return lookup(guilds, p); }
    bool is_ignoring(const Player&, const Player&) const override { return false; }
    bool are_friends(const Player&, const Player&) const override { return false; }

private:
    static std::uint32_t lookup(const std::map<std::uint64_t, std::uint32_t>& m, const Player& p) {
        const auto it = m.find(p.guid().raw);
        return it == m.end() ? 0 : it->second;
    }
};

class FakeCommands final : public ICommands {
public:
    std::map<std::string, CommandHandler> handlers;
    void register_command(std::string name, std::string, std::uint8_t, std::string, CommandHandler handler) override {
        handlers[name] = std::move(handler);
    }
    bool execute(std::string_view, CommandContext&, std::string&) override { return false; }
    bool has_permission(std::uint8_t, std::string_view) const override { return true; }
};

// Reads a payload from the start.
inline ByteBuffer reader(const Packet& packet) { return ByteBuffer(std::span(packet.payload.data())); }

struct Character {
    tf::test::FakeClient client;
    Player* player;
};

struct Fixture {
    tf::test::TestWorld tw{{"s20_progression"}};
    std::shared_ptr<FakeSocial> social = std::make_shared<FakeSocial>();
    Progression* progression = nullptr;
    Leaderboards* leaderboards = nullptr;
    std::int64_t now = parse_utc("2026-12-10T12:00:00Z").value_or(0);

    Fixture() {
        tw.world().services().provide<ISocial>(social);
        progression = dynamic_cast<Progression*>(tw.world().services().get<IProgression>());
        leaderboards = tw.world().services().get<Leaderboards>();
        progression->clock = [this] { return now; };
    }
    Fixture(const Fixture&) = delete;

    Character add(const std::string& name, Faction faction = Faction::seal, float x = 0.0f, std::uint32_t account = 1,
                  std::uint8_t level = 1) {
        auto client = tw.connect();
        tf::test::PlayerSpec spec;
        spec.name = name;
        spec.faction = faction;
        spec.position.x = x;
        spec.account_id = account;
        spec.level = level;
        Player& player = tw.spawn_player(client, spec);
        return {client, &player};
    }

    void enter(Player& player) { tw.world().events().publish(PlayerEnteredWorld{player.guid(), false}); }
    ProgressionState& state(Player& player) { return progression->state(player); }
    bool earned(Player& player, std::uint32_t achievement) { return progression->has_achievement(player, achievement); }

    void save(Player& player) {
        bool ok = false;
        tw.world().characters().save(player, [&](bool saved) { ok = saved; });
        if (!ok) throw std::runtime_error("save failed");
    }

    void regions(Player& player, std::uint32_t count, std::uint32_t first = 1) {
        for (std::uint32_t i = 0; i < count; ++i) tw.world().events().publish(RegionDiscovered{player.guid(), first + i, 1});
    }
};

}  // namespace tf::s20::test
