#include "game/systems/s08_creatures/creature_data.hpp"

#include "common/opcodes.hpp"

#include <algorithm>
#include <set>
#include <unordered_map>

namespace tf::s08 {

using nlohmann::json;

namespace {

template <class T>
std::optional<T> lookup(const std::unordered_map<std::string, T>& table, const std::string& code) {
    auto it = table.find(code);
    return it == table.end() ? std::nullopt : std::optional<T>(it->second);
}

std::optional<CreatureFactionCode> parse_faction(const std::string& code) {
    static const std::unordered_map<std::string, CreatureFactionCode> table = {
        {"HOSTILE", CreatureFactionCode::hostile},
        {"SEAL", CreatureFactionCode::seal},
        {"VEIL", CreatureFactionCode::veil},
        {"NEUTRAL_PASSIVE", CreatureFactionCode::neutral_passive},
        {"NEUTRAL_DEFENSIVE", CreatureFactionCode::neutral_defensive}};
    return lookup(table, code);
}

std::optional<CreatureFlagExtra> parse_flag_extra(const std::string& code) {
    static const std::unordered_map<std::string, CreatureFlagExtra> table = {
        {"NO_XP", CreatureFlagExtra::no_xp},       {"CIVILIAN", CreatureFlagExtra::civilian},
        {"GUARD", CreatureFlagExtra::guard},       {"NO_LOOT", CreatureFlagExtra::no_loot},
        {"CRITTER", CreatureFlagExtra::critter},   {"NO_CORPSE", CreatureFlagExtra::no_corpse}};
    return lookup(table, code);
}

std::optional<CreatureKind> parse_kind(const std::string& code) {
    static const std::unordered_map<std::string, CreatureKind> table = {
        {"BEAST", CreatureKind::beast},         {"HUMANOID", CreatureKind::humanoid},
        {"UNDEAD", CreatureKind::undead},       {"SPIRIT", CreatureKind::spirit},
        {"ELEMENTAL", CreatureKind::elemental}, {"GIANT", CreatureKind::giant},
        {"CRITTER", CreatureKind::critter}};
    return lookup(table, code);
}

std::optional<DamageSchool> parse_school(const std::string& code) {
    static const std::unordered_map<std::string, DamageSchool> table = {
        {"PHYSICAL", DamageSchool::physical}, {"HOLY", DamageSchool::holy},   {"FIRE", DamageSchool::fire},
        {"NATURE", DamageSchool::nature},     {"FROST", DamageSchool::frost}, {"SHADOW", DamageSchool::shadow},
        {"ARCANE", DamageSchool::arcane}};
    return lookup(table, code);
}

std::optional<AiType> parse_ai(const std::string& code) {
    static const std::unordered_map<std::string, AiType> table = {
        {"PASSIVE", AiType::passive}, {"DEFENSIVE", AiType::defensive}, {"AGGRESSIVE", AiType::aggressive}};
    return lookup(table, code);
}

std::optional<MovementType> parse_movement(const std::string& code) {
    static const std::unordered_map<std::string, MovementType> table = {
        {"IDLE", MovementType::idle}, {"WANDER", MovementType::wander}};
    return lookup(table, code);
}

std::optional<PoiKind> parse_poi(const std::string& code) {
    static const std::unordered_map<std::string, PoiKind> table = {
        {"START_LOCATION", PoiKind::start_location}, {"CAPITAL", PoiKind::capital},
        {"GRAVEYARD", PoiKind::graveyard},           {"BREACH", PoiKind::breach},
        {"TOWN", PoiKind::town},                     {"HAMLET", PoiKind::hamlet},
        {"CAMP", PoiKind::camp},                     {"DUNGEON", PoiKind::dungeon},
        {"LANDMARK", PoiKind::landmark},             {"PORT", PoiKind::port}};
    return lookup(table, code);
}

std::optional<Faction> parse_player_faction(const std::string& code) {
    if (code == "SEAL") return Faction::seal;
    if (code == "VEIL") return Faction::veil;
    if (code == "NONE") return Faction::none;  // a place of nobody
    return std::nullopt;
}

std::string where(std::uint32_t entry) { return "creature " + std::to_string(entry) + ": "; }

}  // namespace

std::optional<NpcFlag> parse_npc_flag(const std::string& code) {
    static const std::unordered_map<std::string, NpcFlag> table = {
        {"VENDOR", NpcFlag::vendor},
        {"TRAINER", NpcFlag::trainer},
        {"QUEST_GIVER", NpcFlag::quest_giver},
        {"INNKEEPER", NpcFlag::innkeeper},
        {"FLIGHT_MASTER", NpcFlag::flight_master},
        {"BANKER", NpcFlag::banker},
        {"AUCTIONEER", NpcFlag::auctioneer},
        {"GUARD", NpcFlag::guard},
        {"SPIRIT_HEALER", NpcFlag::spirit_healer},
        {"REPAIR", NpcFlag::repair},
        {"PROFESSION_TRAINER", NpcFlag::profession_trainer},
        {"BATTLEMASTER", NpcFlag::battlemaster},
        {"MAILBOX", NpcFlag::mailbox},
        {"SHIP_CAPTAIN", NpcFlag::ship_captain}};
    return lookup(table, code);
}

std::optional<std::uint8_t> parse_gossip_action(const std::string& code) {
    static const std::unordered_map<std::string, GossipAction> table = {
        {"CLOSE", GossipAction::GOSSIP_ACTION_CLOSE},
        {"OPEN_VENDOR", GossipAction::GOSSIP_ACTION_OPEN_VENDOR},
        {"OPEN_TRAINER", GossipAction::GOSSIP_ACTION_OPEN_TRAINER},
        {"OPEN_BANK", GossipAction::GOSSIP_ACTION_OPEN_BANK},
        {"BIND_HOME", GossipAction::GOSSIP_ACTION_BIND_HOME},
        {"SPIRIT_HEAL", GossipAction::GOSSIP_ACTION_SPIRIT_HEAL},
        {"QUEST_LIST", GossipAction::GOSSIP_ACTION_QUEST_LIST},
        {"OPEN_PROFESSION_TRAINER", GossipAction::GOSSIP_ACTION_OPEN_PROFESSION_TRAINER},
        {"OPEN_AUCTION", GossipAction::GOSSIP_ACTION_OPEN_AUCTION},
        {"OPEN_BATTLEMASTER", GossipAction::GOSSIP_ACTION_OPEN_BATTLEMASTER},
        {"OPEN_FLIGHT_MASTER", GossipAction::GOSSIP_ACTION_OPEN_FLIGHT_MASTER},
        {"TEXT", GossipAction::GOSSIP_ACTION_TEXT},
        {"OPEN_SHIPS", GossipAction::GOSSIP_ACTION_OPEN_SHIPS}};
    auto action = lookup(table, code);
    return action ? std::optional<std::uint8_t>(static_cast<std::uint8_t>(*action)) : std::nullopt;
}

// ------------------------------------------------------------- loading ---

bool CreatureData::load(const ContentFiles& files, std::vector<std::string>& errors) {
    const auto before = errors.size();
    try {
        load_ranks(files.ranks, errors);
        load_damage(files.damage, errors);
        load_templates(files.templates, errors);
        load_spell_facts(files.spells);
        load_scripts(files.scripts, errors);
        load_gossip(files.gossip, errors);
        load_spawns(files.spawns, errors);
        check_trainers(files.trainers, errors);
    } catch (const json::exception& e) {
        errors.push_back(std::string("malformed creature data: ") + e.what());
    }
    return errors.size() == before;
}

// R1: every trainer_id points to a list of 06.
void CreatureData::check_trainers(const json& data, std::vector<std::string>& errors) const {
    std::set<std::uint32_t> known;
    for (const auto& row : data.at("trainers")) known.insert(row.at("trainer_id").get<std::uint32_t>());
    for (const auto& [entry, t] : templates_) {
        if (t.trainer_id != 0 && !known.contains(t.trainer_id))
            errors.push_back(where(entry) + "trainer_id " + std::to_string(t.trainer_id) + " has no list in s06_spells/trainers.json");
    }
}

bool CreatureData::load_templates(const json& data, std::vector<std::string>& errors) {
    for (const auto& row : data.at("templates")) {
        CreatureTemplate t;
        CreatureInfo& info = t.info;
        info.entry = row.at("entry").get<std::uint32_t>();
        const auto at = where(info.entry);
        if (info.entry == 0 || templates_.contains(info.entry)) {
            errors.push_back(at + "entry must be > 0 and unique");
            continue;
        }
        info.name = row.at("name").get<std::string>();
        info.subname = row.value("subname", std::string());
        const int min_level = row.at("level_min").get<int>();
        const int max_level = row.at("level_max").get<int>();
        if (min_level < 1 || max_level > 63 || min_level > max_level) {
            errors.push_back(at + "level_min/level_max out of range");
            continue;
        }
        info.min_level = static_cast<std::uint8_t>(min_level);
        info.max_level = static_cast<std::uint8_t>(max_level);
        info.rank = row.value("rank", std::uint8_t{0});
        if (!ranks_.contains(info.rank)) errors.push_back(at + "unknown rank " + std::to_string(info.rank));

        const auto faction = parse_faction(row.at("faction").get<std::string>());
        if (!faction) errors.push_back(at + "unknown faction");
        info.template_faction = static_cast<std::uint8_t>(faction.value_or(CreatureFactionCode::hostile));
        for (const auto& code : row.value("npc_flags", json::array())) {
            if (auto flag = parse_npc_flag(code.get<std::string>())) {
                info.npc_flags |= static_cast<std::uint32_t>(*flag);
            } else {
                errors.push_back(at + "unknown npc flag " + code.get<std::string>());
            }
        }
        for (const auto& code : row.value("flags_extra", json::array())) {
            if (auto flag = parse_flag_extra(code.get<std::string>())) {
                info.flags_extra |= static_cast<std::uint32_t>(*flag);
            } else {
                errors.push_back(at + "unknown flags_extra " + code.get<std::string>());
            }
        }
        const auto kind = parse_kind(row.value("type", std::string("BEAST")));
        if (!kind) errors.push_back(at + "unknown type");
        info.creature_type = static_cast<std::uint8_t>(kind.value_or(CreatureKind::beast));
        info.family = row.value("family", std::string());
        info.loot_id = row.value("loot_id", 0u);
        info.skinning_loot_id = row.value("skinning_loot_id", 0u);
        info.skinnable = row.value("skinnable", false);
        info.money_min = row.value("money_min", 0u);
        info.money_max = row.value("money_max", 0u);
        if (info.money_min > info.money_max) errors.push_back(at + "money_min > money_max");
        info.experience_modifier = row.value("experience_modifier", 1.0f);
        info.combat_radius = row.value("combat_radius", 0.35f);
        info.gossip_menu_id = row.value("gossip_menu_id", 0u);
        info.sprite_key = row.value("sprite_key", std::string());
        info.race_id = row.value("race_id", std::uint8_t{0});
        if (info.race_id > 8) errors.push_back(at + "race_id must be 1-8");
        if (const auto look = row.find("appearance"); look != row.end()) {
            info.appearance.body_type = look->at("body_type").get<std::uint8_t>();
            info.appearance.skin_tone = look->at("skin_tone").get<std::uint8_t>();
            info.appearance.head = look->at("head").get<std::uint8_t>();
            info.appearance.hair_style = look->at("hair_style").get<std::uint8_t>();
            info.appearance.hair_color = look->at("hair_color").get<std::uint8_t>();
            info.appearance.beard = look->at("beard").get<std::uint8_t>();
            if (info.appearance.body_type > 1) errors.push_back(at + "appearance.body_type must be 0 (male) or 1 (female)");
        } else if (info.npc_flags != 0) {
            errors.push_back(at + "an NPC needs its appearance");
        }

        t.health_mod = row.value("health_mod", 1.0f);
        t.mana_mod = row.value("mana_mod", 0.0f);
        t.armor_mod = row.value("armor_mod", 1.0f);
        t.damage_mod = row.value("damage_mod", 1.0f);
        const auto school = parse_school(row.value("damage_school", std::string("PHYSICAL")));
        if (!school) errors.push_back(at + "unknown damage_school");
        t.damage_school = school.value_or(DamageSchool::physical);
        t.base_attack_ms = row.value("base_attack_ms", 2000u);
        t.speed_walk = row.value("speed_walk", 1.5f);
        t.speed_run = row.value("speed_run", 3.6f);
        const auto ai = parse_ai(row.value("ai_type", std::string("AGGRESSIVE")));
        if (!ai) errors.push_back(at + "unknown ai_type");
        t.ai_type = ai.value_or(AiType::aggressive);
        t.aggro_radius_override = row.value("aggro_radius_override", 0.0f);
        t.assist_group = row.value("assist_group", 0u);
        t.assist_radius = row.value("assist_radius", 3.0f);
        t.flee_health_pct = row.value("flee_health_pct", std::uint8_t{0});
        t.preferred_range = row.value("preferred_range", 0.0f);
        t.leash_radius = row.value("leash_radius", 25.0f);
        const auto movement = parse_movement(row.value("movement_type", std::string("IDLE")));
        if (!movement) errors.push_back(at + "unknown movement_type");
        t.movement_type = movement.value_or(MovementType::idle);
        t.wander_radius = row.value("wander_radius", 0.0f);
        t.regen_health = row.value("regen_health", true);
        t.respawn_secs_override = row.value("respawn_secs_override", 0u);
        t.vendor_entry = row.value("vendor_entry", 0u);
        t.trainer_id = row.value("trainer_id", 0u);
        read_abilities(row, t, at, errors);
        // Shared view for other systems: 04 reads no_xp, 06 reads trainer_id.
        info.trainer_id = t.trainer_id;
        info.no_xp = has_extra_flag(info, CreatureFlagExtra::no_xp);

        if (t.base_attack_ms < 500 || t.speed_walk <= 0 || t.speed_run <= 0 || info.combat_radius <= 0 ||
            t.leash_radius <= 0 || t.flee_health_pct >= 100) {
            errors.push_back(at + "attack time, speeds, radius, leash or flee out of range");
        }
        if (t.movement_type == MovementType::wander && t.wander_radius <= 0) {
            errors.push_back(at + "WANDER needs wander_radius > 0");
        }
        // Spec decision 21 and R21: guards and civilians never give xp nor loot.
        if ((t.is_guard() || has_extra_flag(info, CreatureFlagExtra::civilian) ||
             has_extra_flag(info, CreatureFlagExtra::critter)) &&
            (!has_extra_flag(info, CreatureFlagExtra::no_xp) || !has_extra_flag(info, CreatureFlagExtra::no_loot) ||
             info.loot_id != 0)) {
            errors.push_back(at + "guards, civilians and critters need NO_XP, NO_LOOT and no loot_id");
        }
        if ((info.npc_flags & static_cast<std::uint32_t>(NpcFlag::vendor)) != 0 && t.vendor_entry == 0) {
            errors.push_back(at + "VENDOR needs vendor_entry");
        }
        if ((info.npc_flags & static_cast<std::uint32_t>(NpcFlag::trainer)) != 0 && t.trainer_id == 0) {
            errors.push_back(at + "TRAINER needs trainer_id");
        }
        templates_.emplace(info.entry, std::move(t));
    }
    if (templates_.empty()) errors.push_back("creature_templates.json has no templates");
    return true;
}

bool CreatureData::load_ranks(const json& data, std::vector<std::string>& errors) {
    for (const auto& row : data.at("ranks")) {
        const auto rank = row.at("rank").get<std::uint8_t>();
        RankModifier m;
        m.health_mult = row.at("health_mult").get<float>();
        m.damage_mult = row.at("damage_mult").get<float>();
        m.xp_mult = row.at("xp_mult").get<float>();
        m.respawn_min_secs = row.at("respawn_min_secs").get<std::uint32_t>();
        m.respawn_max_secs = row.at("respawn_max_secs").get<std::uint32_t>();
        m.immune = read_immunities(row.value("immune_to", json::array()), "rank " + std::to_string(rank) + ": ", errors);
        if (m.respawn_min_secs == 0 || m.respawn_min_secs > m.respawn_max_secs) {
            errors.push_back("rank " + std::to_string(rank) + ": respawn_min_secs must be > 0 and <= max");
        }
        ranks_[rank] = m;
    }
    for (std::uint8_t rank = 0; rank <= 4; ++rank) {
        if (!ranks_.contains(rank)) errors.push_back("creature_ranks.json lacks rank " + std::to_string(rank));
    }
    return true;
}

bool CreatureData::load_damage(const json& data, std::vector<std::string>& errors) {
    for (const auto& row : data.at("rows")) {
        const auto level = row.at("level").get<std::uint8_t>();
        const auto low = row.at("damage_min").get<float>();
        const auto high = row.at("damage_max").get<float>();
        if (low <= 0 || low > high) errors.push_back("creature_damage level " + std::to_string(level) + ": bad range");
        damage_rows_[level] = {low, high};
    }
    if (damage_rows_.empty() || damage_rows_.begin()->first != 1) {
        errors.push_back("creature_damage.json must start at level 1");
    }
    return true;
}

bool CreatureData::load_gossip(const json& data, std::vector<std::string>& errors) {
    default_text_key_ = data.value("default_text_key", default_text_key_);
    for (const auto& row : data.at("service_options")) {
        const auto flag = parse_npc_flag(row.at("flag").get<std::string>());
        const auto action = parse_gossip_action(row.at("action").get<std::string>());
        if (!flag || !action) {
            errors.push_back("gossip service option with unknown flag or action");
            continue;
        }
        service_options_.push_back({*flag, {*action, row.at("text_key").get<std::string>()}});
    }
    for (const auto& row : data.at("menus")) {
        GossipMenu menu;
        const auto id = row.at("menu_id").get<std::uint32_t>();
        menu.text_key = row.at("text_key").get<std::string>();
        for (const auto& option : row.value("options", json::array())) {
            const auto action = parse_gossip_action(option.at("action").get<std::string>());
            if (!action) {
                errors.push_back("gossip menu " + std::to_string(id) + ": unknown action");
                continue;
            }
            menu.options.push_back({*action, option.at("text_key").get<std::string>()});
        }
        menus_[id] = std::move(menu);
    }
    for (const auto& [entry, t] : templates_) {
        if (t.info.gossip_menu_id != 0 && !menus_.contains(t.info.gossip_menu_id)) {
            errors.push_back(where(entry) + "unknown gossip_menu_id");
        }
    }
    return true;
}

namespace {

std::optional<SpawnAnchor> parse_anchor(const json& row, std::string& problem) {
    SpawnAnchor anchor;
    anchor.mark = row.value("mark", std::string());
    if (row.contains("place")) {
        anchor.place = row.at("place").get<std::string>();
    } else if (row.contains("zone")) {
        anchor.zone = row.at("zone").get<std::uint32_t>();
        anchor.regions = row.value("regions", std::vector<std::uint32_t>{});
    } else if (row.contains("poi")) {
        anchor.poi = parse_poi(row.at("poi").get<std::string>());
        if (!anchor.poi) {
            problem = "unknown poi kind";
            return std::nullopt;
        }
        if (row.contains("faction")) {
            anchor.faction = parse_player_faction(row.at("faction").get<std::string>());
            if (!anchor.faction) {
                problem = "anchor faction must be SEAL or VEIL";
                return std::nullopt;
            }
        }
        anchor.max_anchors = row.value("max_anchors", 0u);
    } else {
        anchor.map_id = row.at("map").get<std::uint32_t>();
        anchor.x = row.at("x").get<float>();
        anchor.y = row.at("y").get<float>();
    }
    return anchor;
}

}  // namespace

bool CreatureData::load_spawns(const json& data, std::vector<std::string>& errors) {
    std::uint32_t index = 0;
    for (const auto& row : data.value("fixed", json::array())) {
        FixedSpawn spawn;
        spawn.index = index++;
        spawn.entry = row.at("entry").get<std::uint32_t>();
        std::string problem;
        auto anchor = parse_anchor(row.at("anchor"), problem);
        read_patrol(row, spawn.patrol, problem);
        if (!find(spawn.entry)) problem = "unknown entry " + std::to_string(spawn.entry);
        if (anchor && anchor->zone != 0) problem = "a zone anchor is only for rules";
        if (!anchor || !problem.empty()) {
            errors.push_back("fixed spawn " + std::to_string(spawn.index) + ": " + problem);
            continue;
        }
        spawn.anchor = *anchor;
        spawn.dx = row.value("dx", 0.0f);
        spawn.dy = row.value("dy", 0.0f);
        spawn.respawn_secs = row.value("respawn_secs", 0u);
        fixed_.push_back(spawn);
    }
    for (const auto& row : data.value("rules", json::array())) {
        SpawnRule rule;
        rule.rule_id = row.at("rule_id").get<std::uint32_t>();
        const std::string at = "spawn rule " + std::to_string(rule.rule_id) + ": ";
        if (std::any_of(rules_.begin(), rules_.end(), [&](const SpawnRule& r) { return r.rule_id == rule.rule_id; })) {
            errors.push_back(at + "duplicated rule_id");
            continue;
        }
        std::string problem;
        auto anchor = parse_anchor(row.at("anchor"), problem);
        if (!anchor) {
            errors.push_back(at + problem);
            continue;
        }
        rule.anchor = *anchor;
        for (const auto& e : row.at("entries")) {
            WeightedEntry we{e.at("entry").get<std::uint32_t>(), e.value("weight", 1u)};
            if (!find(we.entry) || we.weight == 0) errors.push_back(at + "unknown entry or zero weight");
            rule.entries.push_back(we);
        }
        rule.min_distance = row.value("min_distance", 0.0f);
        rule.start_clearance = row.value("start_clearance", 0.0f);
        rule.own_ground = row.value("own_ground", false);
        rule.attempts = row.value("attempts", 0u);
        // A region is a few hundred tiles wide; what falls outside it is dropped.
        rule.radius = row.value("radius", rule.anchor.zone != 0 ? 200.0f : 10.0f);
        rule.density = row.value("density", 0.0f);
        rule.count_min = row.value("count_min", 1u);
        rule.count_max = row.value("count_max", rule.count_min);
        rule.pack_min = row.value("pack_min", 1u);
        rule.pack_max = row.value("pack_max", rule.pack_min);
        rule.pack_spread = row.value("pack_spread", 2.0f);
        rule.level_offset = row.value("level_offset", 0);
        rule.respawn_secs = row.value("respawn_secs", 0u);
        if (row.contains("movement_type")) rule.movement_type = parse_movement(row.at("movement_type").get<std::string>());
        if (row.contains("wander_radius")) rule.wander_radius = row.at("wander_radius").get<float>();
        if (rule.entries.empty() || rule.count_min > rule.count_max || rule.pack_min == 0 ||
            rule.pack_min > rule.pack_max || rule.radius <= rule.min_distance) {
            errors.push_back(at + "entries, counts, packs or distances out of range");
        }
        if ((rule.anchor.zone != 0) != (rule.density > 0.0f)) errors.push_back(at + "density goes with zone anchors, and only with them");
        rules_.push_back(std::move(rule));
    }
    return true;
}

// ------------------------------------------------------------ queries ---

const CreatureTemplate* CreatureData::find(std::uint32_t entry) const {
    auto it = templates_.find(entry);
    return it == templates_.end() ? nullptr : &it->second;
}

const RankModifier& CreatureData::rank(std::uint8_t rank) const {
    static const RankModifier fallback;
    auto it = ranks_.find(rank);
    return it == ranks_.end() ? fallback : it->second;
}

std::pair<float, float> CreatureData::base_damage(std::uint8_t level) const {
    if (damage_rows_.empty()) return {1.0f, 2.0f};
    auto upper = damage_rows_.lower_bound(level);
    if (upper == damage_rows_.end()) return std::prev(upper)->second;
    if (upper->first == level || upper == damage_rows_.begin()) return upper->second;
    auto lower = std::prev(upper);
    const float t = static_cast<float>(level - lower->first) / static_cast<float>(upper->first - lower->first);
    return {lower->second.first + t * (upper->second.first - lower->second.first),
            lower->second.second + t * (upper->second.second - lower->second.second)};
}

const GossipMenu* CreatureData::menu(std::uint32_t menu_id) const {
    auto it = menus_.find(menu_id);
    return it == menus_.end() ? nullptr : &it->second;
}

}  // namespace tf::s08
