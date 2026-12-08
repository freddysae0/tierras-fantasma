// Item content of system 09 (docs/sistemas/09-objetos.md): the equivalent of
// world.item_template, item_template_locale, class_item_proficiency and the
// repair tables of the WoW emulators, read from server/data/s09_items/*.json.
//
// load() validates every template (R8, R9, R30) and reports each problem with
// the entry that causes it; the system refuses to start if there is any.
#pragma once

#include "game/core/contracts/s09_items.hpp"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <tuple>
#include <unordered_map>
#include <vector>

namespace tf::s09 {

// "0.1" -> {0, 1}. Malformed text -> {255, 255} (never published).
std::pair<int, int> parse_game_version(std::string_view text);

struct CatalogFiles {
    nlohmann::json items;        // items.json
    nlohmann::json texts;        // item_texts.es-ES.json
    nlohmann::json proficiency;  // proficiency.json
    nlohmann::json durability;   // durability.json
};

class ItemCatalog {
public:
    // False if anything is invalid; every problem is appended to `errors`.
    bool load(const CatalogFiles& files, std::string_view game_version, std::vector<std::string>& errors);

    // nullptr if unknown or not published yet in this game version (R30, R31).
    const ItemInfo* find(std::uint32_t entry) const;
    std::size_t size() const { return items_.size(); }
    std::size_t hidden_count() const { return hidden_.size(); }
    template <class Fn>
    void for_each(Fn&& fn) const {
        for (const auto& [entry, info] : items_) fn(info);
    }

    // Can a class at this level use this kind of weapon or armor? (R13, R14)
    bool has_proficiency(std::uint8_t class_id, std::uint8_t level, const ItemInfo& item) const;
    std::uint8_t armor_upgrade_level() const { return armor_upgrade_level_; }

    std::uint32_t repair_cost_per_point(ItemQuality quality, std::uint16_t item_level) const;
    std::uint32_t repair_slot_factor(std::uint8_t inventory_type) const;  // thousandths
    std::uint32_t death_loss_pct() const { return death_loss_pct_; }
    std::uint32_t spirit_healer_loss_pct() const { return spirit_healer_loss_pct_; }

private:
    bool load_items(const CatalogFiles& files, std::pair<int, int> version, std::vector<std::string>& errors);
    bool load_proficiency(const nlohmann::json& data, std::vector<std::string>& errors);
    bool load_durability(const nlohmann::json& data, std::vector<std::string>& errors);

    std::map<std::uint32_t, ItemInfo> items_;  // published in this version
    std::set<std::uint32_t> hidden_;           // valid, but for a later version

    // (class_id, item_class, item_subclass) -> min level
    std::map<std::tuple<std::uint8_t, std::uint8_t, std::uint8_t>, std::uint8_t> proficiency_;
    std::set<std::uint8_t> held_off_hand_classes_;
    std::uint8_t armor_upgrade_level_ = 40;

    struct RepairTier { std::uint8_t quality; std::uint16_t from, to; std::uint32_t cost_per_point; };
    std::vector<RepairTier> repair_tiers_;
    std::unordered_map<std::uint8_t, std::uint32_t> slot_factor_;
    std::uint32_t default_slot_factor_ = 1000;
    std::uint32_t death_loss_pct_ = 10;
    std::uint32_t spirit_healer_loss_pct_ = 25;
};

}  // namespace tf::s09
