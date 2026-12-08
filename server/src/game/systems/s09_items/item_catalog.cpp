#include "game/systems/s09_items/item_catalog.hpp"

#include <algorithm>
#include <charconv>
#include <limits>

namespace tf::s09 {

using nlohmann::json;

namespace {

// Number of subclasses of each item class (table "Tipos y subtipos" of the spec).
constexpr std::uint8_t kSubclassCount[] = {8, 4, 14, 6, 9, 12, 7, 1, 3};
constexpr std::uint8_t kClassWeapon = 2, kClassArmor = 3, kClassContainer = 1;
constexpr std::uint8_t kInvBack = 4, kInvShield = 16, kInvHeldOffHand = 17, kInvBag = 20;

// Reads an unsigned integer field (absent -> fallback). Records an error if it
// is not a non-negative integer that fits in `max`.
std::uint64_t read_uint(const json& row, const char* field, std::uint64_t fallback, std::uint64_t max,
                        const std::string& where, std::vector<std::string>& errors) {
    auto it = row.find(field);
    if (it == row.end()) return fallback;
    if (!it->is_number_integer() || it->get<std::int64_t>() < 0 || it->get<std::uint64_t>() > max) {
        errors.push_back(where + ": '" + field + "' debe ser un entero entre 0 y " + std::to_string(max));
        return fallback;
    }
    return it->get<std::uint64_t>();
}

std::uint8_t read_u8(const json& row, const char* field, std::uint64_t fallback, const std::string& where,
                     std::vector<std::string>& errors) {
    return static_cast<std::uint8_t>(read_uint(row, field, fallback, 255, where, errors));
}

std::uint16_t read_u16(const json& row, const char* field, const std::string& where, std::vector<std::string>& errors) {
    return static_cast<std::uint16_t>(read_uint(row, field, 0, 0xFFFF, where, errors));
}

std::uint32_t read_u32(const json& row, const char* field, std::uint64_t fallback, const std::string& where,
                       std::vector<std::string>& errors) {
    return static_cast<std::uint32_t>(read_uint(row, field, fallback, 0xFFFFFFFFull, where, errors));
}

std::optional<ItemStat> stat_from_name(const std::string& name) {
    static const std::pair<const char*, ItemStat> names[] = {
        {"attack", ItemStat::attack}, {"defense", ItemStat::defense}, {"energy", ItemStat::energy},
        {"health", ItemStat::health}, {"crit", ItemStat::crit},       {"energy_regen", ItemStat::energy_regen}};
    for (const auto& [text, stat] : names) {
        if (name == text) return stat;
    }
    return std::nullopt;
}

std::optional<std::uint32_t> flag_from_name(const std::string& name) {
    if (name == "no_destroy") return item_flag_no_destroy;
    if (name == "no_sell") return item_flag_no_sell;
    if (name == "conjured") return item_flag_conjured;
    return std::nullopt;
}

// Which inventory types fit an item class/subclass (R9: "ranura compatible con el tipo").
bool inventory_type_fits(std::uint8_t item_class, std::uint8_t subclass, std::uint8_t inv) {
    switch (item_class) {
        case kClassWeapon:
            switch (subclass) {
                case 1: case 3: case 5: case 7: case 8: return inv == 15;          // two-handed
                case 9: case 10: case 11: case 12: return inv == 18;               // ranged
                case 13: return inv == 19;                                          // thrown
                default: return inv == 13 || inv == 14;                             // one hand / main hand
            }
        case kClassArmor:
            switch (subclass) {
                case 0: return inv == 2 || inv == 11 || inv == 12 || inv == kInvHeldOffHand;
                case 5: return inv == kInvShield;
                default:
                    if (inv == kInvBack) return subclass == 1;  // cloaks are cloth
                    return inv == 1 || (inv >= 3 && inv <= 10);
            }
        case kClassContainer: return inv == kInvBag;
        default: return inv == 0;
    }
}

}  // namespace

std::pair<int, int> parse_game_version(std::string_view text) {
    const auto dot = text.find('.');
    if (dot == std::string_view::npos) return {255, 255};
    int major = 0, minor = 0;
    const auto a = std::from_chars(text.data(), text.data() + dot, major);
    const auto b = std::from_chars(text.data() + dot + 1, text.data() + text.size(), minor);
    if (a.ec != std::errc() || b.ec != std::errc() || a.ptr != text.data() + dot || b.ptr != text.data() + text.size()) {
        return {255, 255};
    }
    return {major, minor};
}

bool ItemCatalog::load(const CatalogFiles& files, std::string_view game_version, std::vector<std::string>& errors) {
    const std::size_t before = errors.size();
    const auto version = parse_game_version(game_version);
    if (version.first == 255) errors.push_back("versión del juego mal escrita: " + std::string(game_version));
    load_proficiency(files.proficiency, errors);
    load_durability(files.durability, errors);
    load_items(files, version, errors);
    return errors.size() == before;
}

bool ItemCatalog::load_items(const CatalogFiles& files, std::pair<int, int> version, std::vector<std::string>& errors) {
    const json* texts = files.texts.contains("items") ? &files.texts["items"] : nullptr;
    if (!files.items.contains("items") || !files.items["items"].is_array()) {
        errors.push_back("items.json: falta la lista 'items'");
        return false;
    }
    for (const json& row : files.items["items"]) {
        if (!row.is_object() || !row.contains("entry")) {
            errors.push_back("items.json: plantilla sin 'entry'");
            continue;
        }
        std::vector<std::string> row_errors;
        const std::string where = "plantilla " + row["entry"].dump();
        ItemInfo item;
        item.id = read_u32(row, "entry", 0, where, row_errors);
        const std::uint8_t quality = read_u8(row, "quality", 1, where, row_errors);
        item.item_class = read_u8(row, "item_class", 0, where, row_errors);
        item.item_subclass = read_u8(row, "item_subclass", 0, where, row_errors);
        item.inventory_type = read_u8(row, "inventory_type", 0, where, row_errors);
        item.item_level = static_cast<std::uint16_t>(read_uint(row, "item_level", 1, 0xFFFF, where, row_errors));
        item.required_level = read_u8(row, "required_level", 0, where, row_errors);
        item.allowed_classes = read_u32(row, "allowed_classes", 0, where, row_errors);
        item.allowed_races = read_u32(row, "allowed_races", 0, where, row_errors);
        item.required_profession = read_u16(row, "required_profession", where, row_errors);
        item.required_skill = read_u16(row, "required_skill", where, row_errors);
        item.bonding = read_u8(row, "bonding", 0, where, row_errors);
        item.max_stack = read_u32(row, "stack_size", 1, where, row_errors);
        item.max_count = read_u16(row, "max_count", where, row_errors);
        item.unique_equipped = row.value("unique_equipped", false);
        item.bag_slots = read_u8(row, "container_slots", 0, where, row_errors);
        item.buy_price = read_u32(row, "buy_price", 0, where, row_errors);
        item.sell_price = read_u32(row, "sell_price", 0, where, row_errors);
        item.armor = read_u32(row, "armor", 0, where, row_errors);
        item.block = read_u32(row, "block", 0, where, row_errors);
        item.damage_min = read_u32(row, "damage_min", 0, where, row_errors);
        item.damage_max = read_u32(row, "damage_max", 0, where, row_errors);
        item.weapon_speed_ms = read_u32(row, "weapon_speed_ms", 0, where, row_errors);
        item.max_durability = read_u32(row, "max_durability", 0, where, row_errors);
        item.charges = read_u16(row, "charges", where, row_errors);
        item.use_effect_id = read_u32(row, "use_effect_id", 0, where, row_errors);
        item.battle_effect_id = read_u32(row, "battle_effect_id", 0, where, row_errors);
        item.display_id = read_u32(row, "display_id", 0, where, row_errors);
        item.icon_key = row.value("icon_key", std::string());
        const std::string min_version = row.value("min_game_version", std::string("0.1"));

        // R8: quality 0-4.
        if (quality > static_cast<std::uint8_t>(ItemQuality::epic)) {
            row_errors.push_back(where + ": calidad " + std::to_string(quality) + " no válida (0-4)");
        }
        item.quality = static_cast<ItemQuality>(std::min<std::uint8_t>(quality, 4));
        // R9: class and subclass, slot, stack size.
        if (item.item_class >= std::size(kSubclassCount)) {
            row_errors.push_back(where + ": clase de objeto " + std::to_string(item.item_class) + " desconocida");
        } else if (item.item_subclass >= kSubclassCount[item.item_class]) {
            row_errors.push_back(where + ": subclase " + std::to_string(item.item_subclass) + " no existe en la clase " +
                                 std::to_string(item.item_class));
        } else if (!inventory_type_fits(item.item_class, item.item_subclass, item.inventory_type)) {
            row_errors.push_back(where + ": la ranura " + std::to_string(item.inventory_type) +
                                 " no encaja con la clase y subclase");
        }
        if (item.max_stack < 1) row_errors.push_back(where + ": stack_size debe ser al menos 1");
        if (item.inventory_type != 0 && item.max_stack != 1) {
            row_errors.push_back(where + ": un objeto equipable debe tener stack_size 1");
        }
        if (item.bonding > static_cast<std::uint8_t>(ItemBonding::quest)) {
            row_errors.push_back(where + ": bonding " + std::to_string(item.bonding) + " no válido (0-4)");
        }
        if (item.item_class == kClassContainer && item.bag_slots == 0) {
            row_errors.push_back(where + ": una bolsa necesita container_slots > 0");
        }
        if (item.sell_price > item.buy_price && item.buy_price != 0) {
            row_errors.push_back(where + ": sell_price mayor que buy_price");
        }
        if (item.item_class == kClassWeapon && (item.damage_min == 0 || item.damage_max < item.damage_min ||
                                                item.weapon_speed_ms == 0)) {
            row_errors.push_back(where + ": un arma necesita daño mínimo, máximo y velocidad");
        }
        // Stats: up to 4, known names.
        if (row.contains("stats")) {
            if (!row["stats"].is_array() || row["stats"].size() > 4) {
                row_errors.push_back(where + ": 'stats' es una lista de 4 como mucho");
            } else {
                for (const json& s : row["stats"]) {
                    auto stat = stat_from_name(s.value("type", std::string()));
                    if (!stat || !s.contains("value") || !s["value"].is_number_integer()) {
                        row_errors.push_back(where + ": estadística mal escrita: " + s.dump());
                        continue;
                    }
                    item.stats.push_back({static_cast<std::uint8_t>(*stat), s["value"].get<std::int32_t>()});
                }
            }
        }
        for (const json& f : row.value("flags", json::array())) {
            auto flag = flag_from_name(f.is_string() ? f.get<std::string>() : std::string());
            if (!flag) row_errors.push_back(where + ": marca desconocida " + f.dump());
            else item.flags |= *flag;
        }
        // R27: texts out of the code.
        if (!texts || !texts->contains(std::to_string(item.id))) {
            row_errors.push_back(where + ": no tiene nombre en item_texts.es-ES.json");
        } else {
            const json& t = (*texts)[std::to_string(item.id)];
            item.name = t.value("name", std::string());
            item.description = t.value("description", std::string());
            if (item.name.empty()) row_errors.push_back(where + ": nombre vacío");
        }
        // R30: rare and epic only from 0.2.
        const auto item_version = parse_game_version(min_version);
        if (item_version.first == 255) row_errors.push_back(where + ": min_game_version mal escrita");
        if (item.quality >= ItemQuality::rare && item_version < std::pair{0, 2}) {
            row_errors.push_back(where + ": calidad rara o épica necesita min_game_version 0.2 o posterior");
        }
        if (items_.contains(item.id) || hidden_.contains(item.id)) row_errors.push_back(where + ": entry repetido");

        if (!row_errors.empty()) {
            errors.insert(errors.end(), row_errors.begin(), row_errors.end());
            continue;
        }
        if (item_version > version) hidden_.insert(item.id);
        else items_.emplace(item.id, std::move(item));
    }
    return true;
}

bool ItemCatalog::load_proficiency(const json& data, std::vector<std::string>& errors) {
    armor_upgrade_level_ = read_u8(data, "armor_upgrade_level", 40, "proficiency.json", errors);
    if (!data.contains("classes") || !data["classes"].is_array()) {
        errors.push_back("proficiency.json: falta la lista 'classes'");
        return false;
    }
    for (const json& row : data["classes"]) {
        const std::string where = "proficiency.json, clase " + row.value("class_id", json()).dump();
        const std::uint8_t class_id = read_u8(row, "class_id", 0, where, errors);
        auto add_list = [&](const char* field, std::uint8_t item_class, std::uint8_t min_level) {
            for (const json& sub : row.value(field, json::array())) {
                if (!sub.is_number_integer() || sub.get<int>() < 0 || sub.get<int>() >= kSubclassCount[item_class]) {
                    errors.push_back(where + ": subclase no válida en '" + field + "': " + sub.dump());
                    continue;
                }
                proficiency_[{class_id, item_class, sub.get<std::uint8_t>()}] = min_level;
            }
        };
        add_list("armor", kClassArmor, 1);
        add_list("armor_at_upgrade", kClassArmor, armor_upgrade_level_);
        add_list("weapons", kClassWeapon, 1);
        if (row.value("held_off_hand", false)) held_off_hand_classes_.insert(class_id);
    }
    return true;
}

bool ItemCatalog::load_durability(const json& data, std::vector<std::string>& errors) {
    const std::string where = "durability.json";
    death_loss_pct_ = static_cast<std::uint32_t>(read_uint(data, "death_loss_pct", 10, 100, where, errors));
    spirit_healer_loss_pct_ = static_cast<std::uint32_t>(read_uint(data, "spirit_healer_loss_pct", 25, 100, where, errors));
    default_slot_factor_ = read_u32(data, "default_slot_factor", 1000, where, errors);
    for (const json& row : data.value("repair_cost", json::array())) {
        RepairTier tier{read_u8(row, "quality", 0, where, errors),
                        static_cast<std::uint16_t>(read_uint(row, "item_level_from", 1, 0xFFFF, where, errors)),
                        static_cast<std::uint16_t>(read_uint(row, "item_level_to", 0xFFFF, 0xFFFF, where, errors)),
                        read_u32(row, "cost_per_point", 0, where, errors)};
        repair_tiers_.push_back(tier);
    }
    for (const json& row : data.value("repair_slot_factor", json::array())) {
        slot_factor_[read_u8(row, "inventory_type", 0, where, errors)] = read_u32(row, "factor", 1000, where, errors);
    }
    return true;
}

const ItemInfo* ItemCatalog::find(std::uint32_t entry) const {
    auto it = items_.find(entry);
    return it == items_.end() ? nullptr : &it->second;
}

bool ItemCatalog::has_proficiency(std::uint8_t class_id, std::uint8_t level, const ItemInfo& item) const {
    if (item.item_class != kClassWeapon && item.item_class != kClassArmor) return true;
    if (item.item_class == kClassArmor && item.item_subclass == 0) {
        return item.inventory_type != kInvHeldOffHand || held_off_hand_classes_.contains(class_id);
    }
    auto it = proficiency_.find({class_id, item.item_class, item.item_subclass});
    return it != proficiency_.end() && level >= it->second;
}

std::uint32_t ItemCatalog::repair_cost_per_point(ItemQuality quality, std::uint16_t item_level) const {
    for (const auto& tier : repair_tiers_) {
        if (tier.quality == static_cast<std::uint8_t>(quality) && item_level >= tier.from && item_level <= tier.to) {
            return tier.cost_per_point;
        }
    }
    return 0;
}

std::uint32_t ItemCatalog::repair_slot_factor(std::uint8_t inventory_type) const {
    auto it = slot_factor_.find(inventory_type);
    return it == slot_factor_.end() ? default_slot_factor_ : it->second;
}

}  // namespace tf::s09
