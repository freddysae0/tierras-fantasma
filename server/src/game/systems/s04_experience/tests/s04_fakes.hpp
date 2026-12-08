// Fakes of the systems 04 talks to (zones for rest areas, creatures for rank)
// and a small fixture: a TestWorld with s04_experience and one player.
#pragma once

#include "game/core/contracts/s04_experience.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s17_zones.hpp"
#include "game/systems/s04_experience/experience.hpp"
#include "tests/support/test_world.hpp"

#include <map>
#include <memory>

namespace tf::s04::test {

class FakeZones final : public IZones {
public:
    bool rest = false;
    const ZoneInfo* zone_at(const Position&) const override { return nullptr; }
    bool is_rest_area(const Position&) const override { return rest; }
    bool pvp_allowed(const Player&, const Player&) const override { return true; }
    bool teleport(Player& player, const Position& destination) override {
        player.position = destination;
        return true;
    }
};

class FakeCreatures final : public ICreatures {
public:
    std::map<std::uint32_t, CreatureInfo> infos;
    const CreatureInfo* info(std::uint32_t entry) const override {
        auto it = infos.find(entry);
        return it == infos.end() ? nullptr : &it->second;
    }
    Creature* spawn(std::uint32_t, const Position&) override { return nullptr; }
    void despawn(ObjectGuid) override {}
    bool has_npc_flag(const Creature&, NpcFlag) const override { return false; }
};

struct Fixture {
    explicit Fixture(tf::test::PlayerSpec spec = {}, std::vector<std::string> systems = {"s04_experience"})
        : tw(std::move(systems)), client(tw.connect()) {
        zones = std::make_shared<FakeZones>();
        creatures = std::make_shared<FakeCreatures>();
        tw.world().services().provide<IZones>(zones);
        tw.world().services().provide<ICreatures>(creatures);
        player = &tw.spawn_player(client, spec);
        xp = tw.world().services().get<IExperience>();
    }

    XpState& state() { return player->get_or_add<XpState>(); }
    Experience& impl() { return *static_cast<Experience*>(xp); }

    tf::test::TestWorld tw;
    tf::test::FakeClient client;
    std::shared_ptr<FakeZones> zones;
    std::shared_ptr<FakeCreatures> creatures;
    Player* player = nullptr;
    IExperience* xp = nullptr;
};

inline tf::test::PlayerSpec non_human(std::uint8_t level = 1) {
    tf::test::PlayerSpec spec;
    spec.race_id = 2;
    spec.level = level;
    return spec;
}

inline tf::test::PlayerSpec human(std::uint8_t level = 1) {
    tf::test::PlayerSpec spec;
    spec.race_id = 1;
    spec.level = level;
    return spec;
}

}  // namespace tf::s04::test
