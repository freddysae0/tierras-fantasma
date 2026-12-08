#include "game/systems/s10_inventory/inventory_rules.hpp"

#include <algorithm>

namespace tf::s10 {

bool InventoryRules::accepts(std::uint8_t slot, std::uint8_t inventory_type) const {
    if (slot >= kEquipmentSlotCount) return false;
    const auto& list = slots[slot].accepts;
    return std::find(list.begin(), list.end(), inventory_type) != list.end();
}

bool InventoryRules::can_dual_wield(std::uint8_t class_id) const {
    return std::find(dual_wield_classes.begin(), dual_wield_classes.end(), class_id) != dual_wield_classes.end();
}

std::optional<InventoryRules> parse_rules(const nlohmann::json& json, std::string& error) {
    try {
        InventoryRules rules;
        rules.backpack_size = json.at("backpack_size").get<std::uint8_t>();
        rules.one_hand_type = json.at("one_hand_inventory_type").get<std::uint8_t>();
        rules.two_hand_type = json.at("two_hand_inventory_type").get<std::uint8_t>();
        rules.bag_type = json.at("bag_inventory_type").get<std::uint8_t>();
        rules.dual_wield_classes = json.at("dual_wield_classes").get<std::vector<std::uint8_t>>();
        if (rules.backpack_size == 0 || kBackpackStart + rules.backpack_size > 37) {
            error = "backpack_size must be 1-16";
            return std::nullopt;
        }

        std::array<bool, kEquipmentSlotCount> seen{};
        for (const auto& entry : json.at("equipment_slots")) {
            EquipmentSlotRule rule;
            rule.slot = entry.at("slot").get<std::uint8_t>();
            rule.code = entry.at("code").get<std::string>();
            rule.accepts = entry.at("accepts").get<std::vector<std::uint8_t>>();
            rule.armor = entry.at("armor").get<bool>();
            if (rule.slot >= kEquipmentSlotCount || seen[rule.slot]) {
                error = "equipment slot out of range or repeated: " + std::to_string(rule.slot);
                return std::nullopt;
            }
            seen[rule.slot] = true;
            rules.slots[rule.slot] = std::move(rule);
        }
        if (std::find(seen.begin(), seen.end(), false) != seen.end()) {
            error = "every equipment slot 0-16 needs a rule";
            return std::nullopt;
        }

        for (const auto& entry : json.at("starting_items")) {
            auto& list = rules.starting_items[entry.at("class_id").get<std::uint8_t>()];
            for (const auto& item : entry.at("items")) {
                StartingItem starting;
                starting.item_id = item.at("item_id").get<std::uint32_t>();
                starting.count = item.value("count", 1u);
                starting.equip = item.value("equip", false);
                list.push_back(starting);
            }
        }
        return rules;
    } catch (const std::exception& e) {
        error = e.what();
        return std::nullopt;
    }
}

}  // namespace tf::s10
