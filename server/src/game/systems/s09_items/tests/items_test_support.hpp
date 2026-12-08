// Fakes of the systems 09 talks to (10 inventory, 11 money, 03 stats) and
// small helpers shared by the s09_items tests.
#pragma once

#include "common/byte_buffer.hpp"
#include "common/packet.hpp"
#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s09_items.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/core/contracts/s11_money.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s09_items/item_catalog.hpp"
#include "game/systems/s09_items/items_service.hpp"
#include "tests/support/test_world.hpp"

#include <filesystem>
#include <fstream>
#include <map>
#include <memory>

namespace tf::test::s09 {

// Only the equipment matters to 09: slot -> instance guid.
class FakeInventory final : public IInventory {
public:
    std::map<std::uint8_t, std::uint64_t> equipped;

    bool can_store(const Player&, std::uint32_t, std::uint32_t) const override { return true; }
    AddItemResult add_item(Player&, std::uint32_t, std::uint32_t count, bool) override { return {true, count}; }
    bool remove_item(Player&, std::uint32_t, std::uint32_t) override { return true; }
    std::uint32_t count_item(const Player&, std::uint32_t) const override { return 0; }
    std::uint32_t free_slots(const Player&) const override { return 16; }
    std::uint32_t equipped_item(const Player&, std::uint8_t) const override { return 0; }
    float average_item_level(const Player&) const override { return 0.0f; }
    std::uint64_t equipped_item_guid(const Player&, std::uint8_t slot) const override {
        auto it = equipped.find(slot);
        return it == equipped.end() ? 0 : it->second;
    }
};

class FakeMoney final : public IMoney {
public:
    std::uint64_t balance = 0;
    std::uint64_t money(const Player&) const override { return balance; }
    bool modify_money(Player&, std::int64_t delta, MoneyReason) override {
        if (delta < 0 && static_cast<std::uint64_t>(-delta) > balance) return false;
        balance = static_cast<std::uint64_t>(static_cast<std::int64_t>(balance) + delta);
        return true;
    }
};

class FakeStats final : public IUnitStats {
public:
    int recalculations = 0;
    std::uint32_t health(const Entity&) const override { return 100; }
    std::uint32_t max_health(const Entity&) const override { return 100; }
    bool is_alive(const Entity&) const override { return true; }
    std::int32_t modify_health(Entity&, std::int32_t delta) override { return delta; }
    void set_health(Entity&, std::uint32_t) override {}
    PowerType power_type(const Entity&) const override { return PowerType::none; }
    std::uint32_t power(const Entity&) const override { return 0; }
    std::uint32_t max_power(const Entity&) const override { return 0; }
    std::int32_t modify_power(Entity&, std::int32_t delta) override { return delta; }
    std::uint32_t stat(const Entity&, Stat) const override { return 0; }
    std::uint32_t armor(const Entity&) const override { return 0; }
    void recalculate(Entity&) override { ++recalculations; }
};

inline IItems& items_of(TestWorld& tw) { return *tw.world().services().get<IItems>(); }

inline tf::s09::CatalogFiles real_catalog_files() {
    auto read = [](const char* name) {
        std::ifstream in(std::filesystem::path(TF_DATA_DIR) / "s09_items" / name);
        return nlohmann::json::parse(in);
    };
    return {read("items.json"), read("item_texts.es-ES.json"), read("proficiency.json"), read("durability.json")};
}

// Mutable access to an instance, for setting up a test situation.
inline ItemInstance& instance_mut(Player& player, std::uint64_t guid) {
    return player.get<tf::s09::ItemInstances>()->items.at(guid);
}

inline std::int64_t count_rows(db::Database& db, const std::string& sql) {
    auto q = db.prepare(sql);
    q.step();
    return q.column_int(0);
}

}  // namespace tf::test::s09
