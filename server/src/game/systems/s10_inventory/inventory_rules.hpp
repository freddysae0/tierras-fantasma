// Rules of system 10 read from server/data/s10_inventory/inventory.json:
// which inventory_type each equipment slot accepts, who can dual wield and
// the starting items of each class (docs/sistemas/10-inventario-y-equipo.md).
#pragma once

#include <nlohmann/json.hpp>

#include <array>
#include <cstdint>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

namespace tf::s10 {

// Slot numbers of container 0 (the character itself), table R1 of the spec.
constexpr std::uint8_t kEquipmentSlotCount = 17;  // 0-16
constexpr std::uint8_t kSlotMainHand = 14;
constexpr std::uint8_t kSlotOffHand = 15;
constexpr std::uint8_t kBagSlotStart = 17;  // 17-20
constexpr std::uint8_t kBagSlotCount = 4;
constexpr std::uint8_t kBackpackStart = 21;  // 21-36

struct EquipmentSlotRule {
    std::uint8_t slot = 0;
    std::string code;
    std::vector<std::uint8_t> accepts;  // inventory_type values
    bool armor = true;                  // cannot change in combat
};

struct StartingItem {
    std::uint32_t item_id = 0;
    std::uint32_t count = 1;
    bool equip = false;
};

struct InventoryRules {
    std::uint8_t backpack_size = 16;
    std::uint8_t one_hand_type = 13;
    std::uint8_t two_hand_type = 15;
    std::uint8_t bag_type = 20;
    std::vector<std::uint8_t> dual_wield_classes;
    std::array<EquipmentSlotRule, kEquipmentSlotCount> slots{};
    std::unordered_map<std::uint8_t, std::vector<StartingItem>> starting_items;  // by class_id

    bool accepts(std::uint8_t slot, std::uint8_t inventory_type) const;
    bool can_dual_wield(std::uint8_t class_id) const;
    std::uint8_t backpack_end() const { return static_cast<std::uint8_t>(kBackpackStart + backpack_size); }
};

// nullopt and `error` filled if the JSON is invalid.
std::optional<InventoryRules> parse_rules(const nlohmann::json& json, std::string& error);

}  // namespace tf::s10
