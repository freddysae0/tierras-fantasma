// The numbers of group_size.json, played: how a fight goes for one person with
// the gear of their level and only their automatic attack.
#include "game/core/contracts/s09_items.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/systems/s25_dungeons/tests/dungeon_fixture.hpp"

#include <iostream>

using namespace tf;
using namespace tf::s25::test;
using std::chrono::milliseconds;

namespace {

void wear(DungeonWorld& w, Hero& hero, std::uint32_t item) {
    constexpr std::uint8_t kFirstBagSlot = 21;
    TF_CHECK(w.service<IInventory>().add_item(w.player(hero), item, 1).ok);
    std::uint64_t guid = 0;
    for (const auto* instance : w.service<IItems>().instances(w.player(hero))) {
        if (instance->entry == item) guid = instance->guid;
    }
    hero.client.send(Opcode::CMSG_EQUIP_ITEM, [&](ByteBuffer& b) {
        b.write_u32(1);
        b.write_u8(0);
        b.write_u8(kFirstBagSlot);
        b.write_u64(guid);
    });
    w.tw.advance(milliseconds(1000));
}

struct Fight {
    bool won = false;
    int seconds = 0;
    double damage_taken = 0;  // in parts of the health of the player
};

// The health of the player is refilled on every step, to measure the whole fight.
Fight fight(DungeonWorld& w, Hero& hero, std::uint32_t entry) {
    auto& stats = w.service<IUnitStats>();
    Creature* enemy = w.creature(entry, w.map_of(hero));
    const auto guid = enemy->guid();
    w.put(hero, enemy->position.x - 1.2f, enemy->position.y);
    Fight out;
    for (int step = 0; step < 6000; ++step) {
        enemy = w.world().find_creature(guid);
        if (!enemy || !stats.is_alive(*enemy)) {
            out.won = true;
            break;
        }
        Player& player = w.player(hero);
        if (!w.service<ICombat>().victim_of(player).empty() || w.service<ICombat>().start_attack(player, *enemy)) w.tw.tick();
        const auto max = stats.max_health(player);
        out.damage_taken += 1.0 - static_cast<double>(stats.health(player)) / max;
        stats.set_health(player, max);
        out.seconds = (step + 1) / 20;
    }
    return out;
}

}  // namespace

TF_TEST(dungeon_alone_with_the_gear_of_the_level) {
    DungeonWorld w;
    auto hero = w.hero();
    for (const std::uint32_t item : {141u, 252u, 255u, 240u, 241u}) wear(w, hero, item);
    TF_CHECK(w.enter(hero) == DungeonResult::DUNGEON_OK);
    w.tw.advance(milliseconds(2000));
    for (const std::uint32_t entry : {4u, 4u, 10u, 12u}) {
        const auto result = fight(w, hero, entry);
        std::cout << "\n    entry " << entry << ": " << result.seconds << " s, " << result.damage_taken << " times their health";
        TF_CHECK(result.won);
        TF_CHECK(result.damage_taken < 1.0);  // alive at the end, and without using any skill
    }
}
