#include "game/systems/s13_professions/professions.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"
#include "common/session.hpp"
#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/core/contracts/s11_money.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/core/game_events.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <random>

namespace tf::s13 {

namespace {

constexpr std::uint8_t r(ProfessionResult v) { return static_cast<std::uint8_t>(v); }
constexpr std::uint8_t r(GatherResult v) { return static_cast<std::uint8_t>(v); }
constexpr std::uint8_t r(CraftResult v) { return static_cast<std::uint8_t>(v); }

float centre_distance(const Position& a, const Position& b) { return std::hypot(a.x - b.x, a.y - b.y); }

const char* profession_tag(std::uint32_t profession_id) {
    switch (profession_id) {
        case 1: return "mining";
        case 2: return "herbalism";
        case 4: return "blacksmithing";
        case 5: return "alchemy";
        default: return "other";
    }
}

std::string metric(const char* name, std::uint32_t profession_id) {
    return std::string(name) + "." + profession_tag(profession_id);
}

}  // namespace

Professions::Professions(World& world, Settings settings, Catalog catalog)
    : world_(world), settings_(settings), catalog_(std::move(catalog)) {
    base_seed_ = settings_.rng_seed != 0 ? settings_.rng_seed : (static_cast<std::uint64_t>(std::random_device{}()) << 32) ^ std::random_device{}();
}

// ------------------------------------------------------------ queries ---

ProfessionState& Professions::state(Player& player) {
    auto& s = player.get_or_add<ProfessionState>();
    if (!s.initialized) {
        s.vigor = settings_.max_vigor;  // a new character starts rested
        s.initialized = true;
    }
    return s;
}

std::uint16_t Professions::skill(const Player& player, std::uint32_t skill_id) const {
    const auto* s = player.get<ProfessionState>();
    if (!s) return 0;
    auto it = s->professions.find(skill_id);
    return it == s->professions.end() ? 0 : it->second.skill;
}

bool Professions::knows_recipe(const Player& player, std::uint32_t recipe_id) const {
    const auto* s = player.get<ProfessionState>();
    return s && s->recipes.contains(recipe_id);
}

std::uint16_t Professions::vigor(const Player& player) const {
    const auto* s = player.get<ProfessionState>();
    return s && s->initialized ? s->vigor : settings_.max_vigor;
}

std::vector<GatherNodeInfo> Professions::gather_nodes(std::uint32_t map_id) const {
    std::vector<GatherNodeInfo> list;
    for (const auto& [guid, node] : nodes_) {
        if (node->active && node->position.map_id == map_id) list.push_back({guid, node->node_type, node->position, node->charges});
    }
    std::sort(list.begin(), list.end(), [](const auto& a, const auto& b) { return a.guid < b.guid; });
    return list;
}

bool Professions::is_battle_supply(std::uint32_t item_id) const {
    return std::any_of(catalog_.recipes().begin(), catalog_.recipes().end(),
                       [&](const auto& entry) { return entry.second.battle_supply && entry.second.result_item == item_id; });
}

GatherNode* Professions::node(ObjectGuid guid) {
    auto it = nodes_.find(guid);
    return it == nodes_.end() ? nullptr : it->second.get();
}

bool Professions::has_item(const Player& player, std::uint32_t item_id) const {
    auto* inventory = world_.services().get<IInventory>();
    return inventory && inventory->count_item(player, item_id) > 0;
}

std::uint64_t Professions::next_seed() { return mix_seed(base_seed_, ++action_counter_); }

// ------------------------------------------------------------ packets ---

void Professions::send_skill_update(Player& player, std::uint32_t profession_id) {
    const auto& s = state(player);
    Packet packet{Opcode::SMSG_SKILL_UPDATE, {}};
    auto it = s.professions.find(profession_id);
    packet.payload.write_u32(profession_id);
    packet.payload.write_u16(it == s.professions.end() ? 0 : it->second.skill);
    packet.payload.write_u16(it == s.professions.end() ? 0 : it->second.max_skill);
    packet.payload.write_u8(it == s.professions.end() ? 0 : it->second.rank);
    world_.send_to(player, std::move(packet));
}

void Professions::send_learn_result(Player& player, std::uint8_t result, std::uint32_t profession_id, std::uint8_t rank,
                                    const std::vector<std::uint32_t>& recipes) {
    Packet packet{Opcode::SMSG_LEARN_PROFESSION_RESULT, {}};
    packet.payload.write_u8(result);
    packet.payload.write_u32(profession_id);
    packet.payload.write_u8(rank);
    packet.payload.write_u8(static_cast<std::uint8_t>(std::min<std::size_t>(recipes.size(), 255)));
    for (std::size_t i = 0; i < recipes.size() && i < 255; ++i) packet.payload.write_u32(recipes[i]);
    world_.send_to(player, std::move(packet));
}

void Professions::send_gather_result(Player& player, std::uint8_t result, ObjectGuid node,
                                     const std::vector<std::pair<std::uint32_t, std::uint32_t>>& items) {
    Packet packet{Opcode::SMSG_GATHER_RESULT, {}};
    packet.payload.write_u8(result);
    packet.payload.write_u64(node.raw);
    packet.payload.write_u8(static_cast<std::uint8_t>(items.size()));
    for (const auto& [item, count] : items) {
        packet.payload.write_u32(item);
        packet.payload.write_u32(count);
    }
    packet.payload.write_u16(state(player).vigor);
    world_.send_to(player, std::move(packet));
}

void Professions::send_craft_result(Player& player, std::uint8_t result, std::uint32_t recipe_id, std::uint32_t item_id,
                                    std::uint32_t count, std::uint16_t skill_after) {
    Packet packet{Opcode::SMSG_CRAFT_RESULT, {}};
    packet.payload.write_u8(result);
    packet.payload.write_u32(recipe_id);
    packet.payload.write_u32(item_id);
    packet.payload.write_u32(count);
    packet.payload.write_u16(skill_after);
    world_.send_to(player, std::move(packet));
}

void Professions::on_enter_world(Player& player) {
    const auto& s = state(player);
    Packet packet{Opcode::SMSG_PROFESSIONS, {}};
    packet.payload.write_u16(s.vigor);
    packet.payload.write_u16(settings_.max_vigor);
    packet.payload.write_u8(static_cast<std::uint8_t>(s.professions.size()));
    for (const auto& [id, learned] : s.professions) {
        packet.payload.write_u32(id);
        packet.payload.write_u16(learned.skill);
        packet.payload.write_u16(learned.max_skill);
        packet.payload.write_u8(learned.rank);
    }
    const auto recipe_count = std::min<std::size_t>(s.recipes.size(), 255);
    packet.payload.write_u8(static_cast<std::uint8_t>(recipe_count));
    std::size_t written = 0;
    for (const auto& [id, learned_at] : s.recipes) {
        if (written++ == recipe_count) break;
        packet.payload.write_u32(id);
    }
    world_.send_to(player, std::move(packet));
}

// ----------------------------------------------------------- learning ---

bool Professions::near_trainer(const Player& player, ObjectGuid trainer, std::uint32_t profession_id,
                               std::uint8_t* max_rank) const {
    Creature* creature = world_.find_creature(trainer);
    if (!creature || creature->position.map_id != player.position.map_id) return false;
    if (centre_distance(creature->position, player.position) > settings_.trainer_range) return false;
    const auto* info = catalog_.trainer(creature->entry, profession_id);
    if (!info) return false;
    auto* creatures = world_.services().get<ICreatures>();  // alive, of its faction… (08, R18)
    if (!creatures || !creatures->can_interact(player, *creature, NpcFlag::profession_trainer)) return false;
    if (max_rank) *max_rank = info->max_rank;
    return true;
}

void Professions::handle_learn_profession(Session& session, Packet& packet) {
    Player* player = world_.player_of(session);
    const auto trainer = packet.payload.read_u64();
    const auto profession_id = packet.payload.read_u32();
    if (!player || !trainer || !profession_id) return;
    auto& s = state(*player);
    auto fail = [&](ProfessionResult result) { send_learn_result(*player, r(result), *profession_id, 0); };

    const auto* profession = catalog_.profession(*profession_id);
    if (!profession) return fail(ProfessionResult::PROF_UNKNOWN);
    if (profession->min_game_version > settings_.realm_game_version) return fail(ProfessionResult::PROF_NOT_AVAILABLE);
    std::uint8_t trainer_max_rank = 0;
    if (!near_trainer(*player, ObjectGuid{*trainer}, *profession_id, &trainer_max_rank)) {
        return fail(ProfessionResult::PROF_NO_TRAINER);
    }

    auto known = s.professions.find(*profession_id);
    const std::uint8_t next_rank = known == s.professions.end() ? 1 : static_cast<std::uint8_t>(known->second.rank + 1);
    const auto* rank = catalog_.rank(next_rank);
    if (!rank || next_rank > trainer_max_rank) return fail(ProfessionResult::PROF_MAX_RANK);
    if (next_rank == 1 && profession->primary()) {
        const auto primaries = std::count_if(s.professions.begin(), s.professions.end(), [&](const auto& entry) {
            const auto* p = catalog_.profession(entry.first);
            return p && p->primary();
        });
        if (primaries >= 2) return fail(ProfessionResult::PROF_TOO_MANY);  // R2
    }
    const auto min_level = profession->kind == ProfessionKind::crafting ? rank->min_level_crafting : rank->min_level_gathering;
    if (player->level < min_level) return fail(ProfessionResult::PROF_LEVEL_TOO_LOW);
    const std::uint16_t current_skill = known == s.professions.end() ? 0 : known->second.skill;
    if (current_skill < rank->min_skill_to_learn) return fail(ProfessionResult::PROF_SKILL_TOO_LOW);
    if (rank->cost > 0) {
        auto* money = world_.services().get<IMoney>();
        if (!money) return fail(ProfessionResult::PROF_UNAVAILABLE);
        if (money->money(*player) < rank->cost) return fail(ProfessionResult::PROF_NOT_ENOUGH_MONEY);
        if (!money->modify_money(*player, -static_cast<std::int64_t>(rank->cost), MoneyReason::training)) {
            return fail(ProfessionResult::PROF_NOT_ENOUGH_MONEY);
        }
        metrics().increment(metric("training_spent_total", *profession_id), rank->cost);
    }

    std::vector<std::uint32_t> new_recipes;
    const auto now = db::unix_now();
    if (next_rank == 1) {  // R4: skill 1, cap of Apprentice, starting recipes
        s.professions[*profession_id] = LearnedProfession{1, rank->max_skill, 1, now};
        for (const auto& [id, recipe] : catalog_.recipes()) {
            if (recipe.profession_id == *profession_id && recipe.source == RecipeSource::start &&
                recipe.min_game_version <= settings_.realm_game_version && s.recipes.emplace(id, now).second) {
                new_recipes.push_back(id);
            }
        }
        metrics().increment(metric("professions_chosen_total", *profession_id));
    } else {
        known->second.rank = next_rank;
        known->second.max_skill = rank->max_skill;
    }
    log::info("profession.learned", {{"character_guid", player->guid().counter()},
                                     {"profession_id", *profession_id},
                                     {"rank", static_cast<int>(next_rank)},
                                     {"cost", rank->cost}});
    send_learn_result(*player, r(ProfessionResult::PROF_OK), *profession_id, next_rank, new_recipes);
    send_skill_update(*player, *profession_id);
}

void Professions::handle_unlearn_profession(Session& session, Packet& packet) {
    Player* player = world_.player_of(session);
    const auto profession_id = packet.payload.read_u32();
    const auto confirm = packet.payload.read_u8();
    if (!player || !profession_id || !confirm) return;
    auto& s = state(*player);
    auto fail = [&](ProfessionResult result) { send_learn_result(*player, r(result), *profession_id, 0); };

    const auto* profession = catalog_.profession(*profession_id);
    if (!profession || !s.professions.contains(*profession_id)) return fail(ProfessionResult::PROF_NOT_LEARNED);
    if (!profession->primary()) return fail(ProfessionResult::PROF_CANNOT_UNLEARN);  // R5
    if (*confirm != 1) return fail(ProfessionResult::PROF_NOT_CONFIRMED);

    s.professions.erase(*profession_id);
    std::erase_if(s.recipes, [&](const auto& entry) {
        const auto* recipe = catalog_.recipe(entry.first);
        return recipe && recipe->profession_id == *profession_id;
    });
    log::info("profession.unlearned", {{"character_guid", player->guid().counter()}, {"profession_id", *profession_id}});
    send_learn_result(*player, r(ProfessionResult::PROF_OK), *profession_id, 0);
    send_skill_update(*player, *profession_id);
}

void Professions::handle_learn_recipe(Session& session, Packet& packet) {
    Player* player = world_.player_of(session);
    const auto trainer = packet.payload.read_u64();
    const auto recipe_id = packet.payload.read_u32();
    if (!player || !trainer || !recipe_id) return;
    auto& s = state(*player);
    auto reply = [&](ProfessionResult result) {
        Packet out{Opcode::SMSG_LEARN_RECIPE_RESULT, {}};
        out.payload.write_u8(r(result));
        out.payload.write_u32(*recipe_id);
        world_.send_to(*player, std::move(out));
    };

    const auto* recipe = catalog_.recipe(*recipe_id);
    if (!recipe) return reply(ProfessionResult::PROF_UNKNOWN);
    if (recipe->min_game_version > settings_.realm_game_version || recipe->source != RecipeSource::trainer) {
        return reply(ProfessionResult::PROF_NOT_AVAILABLE);
    }
    if (!near_trainer(*player, ObjectGuid{*trainer}, recipe->profession_id, nullptr)) return reply(ProfessionResult::PROF_NO_TRAINER);
    auto known = s.professions.find(recipe->profession_id);
    if (known == s.professions.end()) return reply(ProfessionResult::PROF_NOT_LEARNED);
    if (s.recipes.contains(*recipe_id)) return reply(ProfessionResult::PROF_ALREADY_KNOWN);  // R7
    if (known->second.skill < recipe->skill_required) return reply(ProfessionResult::PROF_SKILL_TOO_LOW);
    if (recipe->trainer_cost > 0) {
        auto* money = world_.services().get<IMoney>();
        if (!money) return reply(ProfessionResult::PROF_UNAVAILABLE);
        if (money->money(*player) < recipe->trainer_cost ||
            !money->modify_money(*player, -static_cast<std::int64_t>(recipe->trainer_cost), MoneyReason::training)) {
            return reply(ProfessionResult::PROF_NOT_ENOUGH_MONEY);
        }
        metrics().increment(metric("training_spent_total", recipe->profession_id), recipe->trainer_cost);
    }
    s.recipes.emplace(*recipe_id, db::unix_now());
    log::info("recipe.learned", {{"character_guid", player->guid().counter()}, {"recipe_id", *recipe_id}, {"source", "TRAINER"}});
    reply(ProfessionResult::PROF_OK);
}

// ---------------------------------------------------------- skill-ups ---

std::uint16_t Professions::try_skill_up(Player& player, std::uint32_t profession_id, double chance, Rng& rng) {
    auto& s = state(player);
    auto it = s.professions.find(profession_id);
    if (it == s.professions.end()) return 0;
    auto& learned = it->second;
    // Always draw, so the sequence of a seed does not depend on the cap.
    const bool roll = rng.unit() < chance;
    if (roll && learned.skill < learned.max_skill) {  // R8, R11
        ++learned.skill;
        world_.events().publish(ProfessionSkillUp{player.guid(), profession_id, learned.skill});
        send_skill_update(player, profession_id);
    }
    return learned.skill;
}

// -------------------------------------------------------------- nodes ---

void Professions::spawn_nodes() {
    nodes_spawned_ = true;
    const auto& rules = catalog_.spawns();
    auto* terrain = world_.services().get<ITerrain>();

    for (const auto map_id : rules.maps) {
        Rng rng(mix_seed(terrain ? terrain->seed(map_id) : rules.seed, 13'000 + map_id));
        auto usable = [&](float x, float y) {
            if (!terrain) return true;
            const auto info = terrain->at(map_id, x, y);
            return info.walkable && !info.water && terrain->is_walkable(map_id, x, y) && !terrain->place_at(map_id, x, y);
        };
        auto place = [&](float cx, float cy, float radius, const std::vector<std::uint32_t>& types) {
            if (types.empty()) return;
            for (int attempt = 0; attempt < 10; ++attempt) {
                const double angle = rng.unit() * 6.283185307179586;
                const double dist = std::sqrt(rng.unit()) * radius;
                const float x = cx + static_cast<float>(std::cos(angle) * dist);
                const float y = cy + static_cast<float>(std::sin(angle) * dist);
                const auto type = types[rng.between(0, static_cast<std::uint32_t>(types.size() - 1))];
                if (!usable(x, y)) continue;
                auto guid = ObjectGuid::make(GuidType::game_object, world_.next_counter(GuidType::game_object));
                auto node = std::make_unique<GatherNode>(guid);
                node->position = Position{map_id, x, y, Facing::south};
                node->radius = 0.5f;
                node->node_type = type;
                auto& display = node->add<ObjectDisplay>();
                display.template_id = type;
                display.name = catalog_.node_type(type)->name;
                GatherNode& ref = *node;
                nodes_.emplace(guid, std::move(node));
                activate(ref);
                return;
            }
        };

        const auto regions = terrain && rules.per_region > 0 ? terrain->regions(map_id) : std::vector<RegionInfo>{};
        if (!regions.empty()) {  // generated world: around every land region (L5)
            for (const auto& region : regions) {
                if (!region.land) continue;
                auto rule = std::find_if(rules.region_rules.begin(), rules.region_rules.end(),
                                         [&](const RegionSpawnRule& r) { return region.level <= r.max_region_level; });
                if (rule == rules.region_rules.end()) continue;
                for (std::uint32_t i = 0; i < rules.per_region; ++i) {
                    place(region.center_x, region.center_y, rules.region_radius, rule->node_types);
                }
            }
        } else {  // no regions: fixed areas from data
            for (const auto& area : rules.areas) {
                if (area.map_id != map_id) continue;
                for (std::uint32_t i = 0; i < area.count; ++i) place(area.x, area.y, area.radius, area.node_types);
            }
        }
    }
    log::info("professions.nodes_spawned", {{"nodes", nodes_.size()}});
}

void Professions::activate(GatherNode& node) {
    const auto* type = catalog_.node_type(node.node_type);
    Rng rng(mix_seed(base_seed_ ^ node.guid().raw, ++node.spawn_count));
    node.charges = static_cast<std::uint8_t>(rng.between(type->charges_min, type->charges_max));
    node.active = true;
    node.busy_by = {};
    if (auto* visibility = world_.services().get<IVisibility>()) visibility->add_entity(node);
    world_.events().publish(EntitySpawned{node.guid()});
}

void Professions::deplete(GatherNode& node) {
    const auto* type = catalog_.node_type(node.node_type);
    node.active = false;
    node.busy_by = {};
    node.respawn_at_ms = world_.now_ms() + static_cast<std::uint64_t>(type->respawn_seconds) * 1000;
    world_.events().publish(EntityDespawned{node.guid()});
    if (auto* visibility = world_.services().get<IVisibility>()) visibility->remove_entity(node.guid());
}

// ---------------------------------------------------------- gathering ---

std::uint8_t Professions::check_gather(Player& player, const GatherNode& node) const {
    if (!node.active) return r(GatherResult::GATHER_DEPLETED);
    if (!node.busy_by.empty() && node.busy_by != player.guid()) return r(GatherResult::GATHER_BUSY);
    if (node.position.map_id != player.position.map_id ||
        centre_distance(node.position, player.position) - node.radius - player.radius > settings_.gather_range) {
        return r(GatherResult::GATHER_TOO_FAR);
    }
    const auto* type = catalog_.node_type(node.node_type);
    const auto* profession = catalog_.profession(type->profession_id);
    const auto* s = player.get<ProfessionState>();
    if (!s) return r(GatherResult::GATHER_NOT_LEARNED);
    auto learned = s->professions.find(type->profession_id);
    if (learned == s->professions.end()) return r(GatherResult::GATHER_NOT_LEARNED);
    if (learned->second.skill < type->required_skill) return r(GatherResult::GATHER_SKILL_TOO_LOW);
    if (!world_.services().get<IInventory>()) return r(GatherResult::GATHER_UNAVAILABLE);
    if (profession->tool_item != 0 && !has_item(player, profession->tool_item)) return r(GatherResult::GATHER_NO_TOOL);
    if (s->vigor < type->vigor_cost) return r(GatherResult::GATHER_NO_VIGOR);
    return r(GatherResult::GATHER_OK);
}

void Professions::handle_gather(Session& session, Packet& packet) {
    Player* player = world_.player_of(session);
    const auto guid = packet.payload.read_u64();
    if (!player || !guid) return;
    state(*player);
    GatherNode* target = node(ObjectGuid{*guid});
    if (!target) return send_gather_result(*player, r(GatherResult::GATHER_NO_NODE), ObjectGuid{*guid});
    auto& cast = player->get_or_add<ProfessionCast>();
    if (cast.kind != ProfessionCast::Kind::none) return send_gather_result(*player, r(GatherResult::GATHER_BUSY), target->guid());
    const auto result = check_gather(*player, *target);
    if (result != r(GatherResult::GATHER_OK)) return send_gather_result(*player, result, target->guid());

    const auto* type = catalog_.node_type(target->node_type);
    const auto* profession = catalog_.profession(type->profession_id);
    std::uint32_t cast_ms = type->cast_ms;
    if (profession->speed_item != 0 && has_item(*player, profession->speed_item)) cast_ms = cast_ms * 9 / 10;  // R25
    target->busy_by = player->guid();
    cast = ProfessionCast{};
    cast.kind = ProfessionCast::Kind::gather;
    cast.node = target->guid();
    cast.ends_at_ms = world_.now_ms() + cast_ms;
    cast.start = player->position;

    Packet start{Opcode::SMSG_GATHER_START, {}};
    start.payload.write_u64(target->guid().raw);
    start.payload.write_u32(cast_ms);
    world_.send_to(*player, std::move(start));
}

void Professions::finish_gather(Player& player, ProfessionCast& cast) {
    const ObjectGuid guid = cast.node;
    cast = ProfessionCast{};
    GatherNode* target = node(guid);
    if (!target) return send_gather_result(player, r(GatherResult::GATHER_NO_NODE), guid);
    const auto result = check_gather(player, *target);
    if (result != r(GatherResult::GATHER_OK)) {
        if (target->busy_by == player.guid()) target->busy_by = {};
        return send_gather_result(player, result, guid);
    }

    const auto* type = catalog_.node_type(target->node_type);
    const auto* profession = catalog_.profession(type->profession_id);
    auto* inventory = world_.services().get<IInventory>();
    auto& s = state(player);
    const std::uint16_t skill_before = s.professions[type->profession_id].skill;
    const auto color = difficulty(skill_before, type->skill_yellow, type->skill_green, type->skill_grey);

    const std::uint64_t seed = next_seed();
    Rng rng(seed);
    std::vector<std::pair<std::uint32_t, std::uint32_t>> items;
    for (const auto& loot : type->loot) {
        if (loot.chance_pct < 100 && !rng.chance_pct(loot.chance_pct)) continue;
        items.emplace_back(loot.item_id, rng.between(loot.min, loot.max));
    }
    // R24: elves and druids may get one more unit of the main resource.
    const auto extra_pct = catalog_.modifier(ModifierKind::extra_yield_pct, player.race_id, player.class_id, *profession);
    const bool extra = rng.chance_pct(extra_pct);
    if (extra && !items.empty()) ++items.front().second;

    for (const auto& [item, count] : items) {
        if (!inventory->can_store(player, item, count)) {
            target->busy_by = {};
            return send_gather_result(player, r(GatherResult::GATHER_INV_FULL), guid);
        }
    }
    bool first = true;
    for (const auto& [item, count] : items) {
        inventory->add_item(player, item, count);
        // 04 gives XP once per action: only the main resource carries the colour.
        world_.events().publish(ResourceGathered{player.guid(), type->id, item, count, type->level,
                                                 first ? static_cast<std::uint8_t>(color) : std::uint8_t{0}});
        first = false;
    }
    s.vigor = static_cast<std::uint16_t>(s.vigor - type->vigor_cost);
    target->busy_by = {};
    if (--target->charges == 0) deplete(*target);

    const auto skill_after = try_skill_up(player, type->profession_id,
                                          skill_up_chance(skill_before, type->skill_yellow, type->skill_green, type->skill_grey), rng);
    metrics().increment(metric("gather_completed_total", type->profession_id));
    log::info("gather.completed", {{"character_guid", player.guid().counter()},
                                   {"node_type", type->id},
                                   {"seed", std::to_string(seed)},
                                   {"items", items.size()},
                                   {"extra_unit", extra},
                                   {"vigor_after", s.vigor},
                                   {"skill_before", skill_before},
                                   {"skill_after", skill_after}});
    send_gather_result(player, r(GatherResult::GATHER_OK), guid, items);
}

// ----------------------------------------------------------- crafting ---

bool Professions::near_station(const Player& player, const std::string& station) const {
    for (const auto& point : catalog_.stations()) {
        if (point.station == station && point.map_id == player.position.map_id &&
            centre_distance(Position{point.map_id, point.x, point.y, Facing::south}, player.position) <= settings_.station_range) {
            return true;
        }
    }
    const auto& capital_stations = catalog_.capital_stations();
    if (std::find(capital_stations.begin(), capital_stations.end(), station) == capital_stations.end()) return false;
    if (auto* terrain = world_.services().get<ITerrain>()) {
        // FORGE stands at the mark "forge" of the plan of the city; without a plan, at its centre.
        std::string mark = station;
        for (char& c : mark) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
        for (const auto& capital : terrain->points_of_interest(player.position.map_id, PoiKind::capital)) {
            const auto at = terrain->mark(capital.key, mark).value_or(Position{capital.map_id, capital.x, capital.y, Facing::south});
            if (centre_distance(at, player.position) <= catalog_.capital_station_radius()) return true;
        }
    }
    return false;
}

std::uint8_t Professions::check_craft(Player& player, const RecipeInfo& recipe) const {
    auto* inventory = world_.services().get<IInventory>();
    if (!inventory) return r(CraftResult::CRAFT_UNAVAILABLE);
    const auto* s = player.get<ProfessionState>();
    if (!s || !s->recipes.contains(recipe.id)) return r(CraftResult::CRAFT_UNKNOWN_RECIPE);
    auto learned = s->professions.find(recipe.profession_id);
    if (learned == s->professions.end() || learned->second.skill < recipe.skill_required) {
        return r(CraftResult::CRAFT_SKILL_TOO_LOW);
    }
    if (auto* stats = world_.services().get<IUnitStats>(); stats && !stats->is_alive(player)) return r(CraftResult::CRAFT_DEAD);
    if (auto* combat = world_.services().get<ICombat>(); combat && combat->in_combat(player)) return r(CraftResult::CRAFT_IN_COMBAT);
    if (recipe.tool_item != 0 && inventory->count_item(player, recipe.tool_item) == 0) return r(CraftResult::CRAFT_NO_TOOL);
    if (!recipe.station.empty() && !near_station(player, recipe.station)) return r(CraftResult::CRAFT_NO_STATION);
    for (const auto& reagent : recipe.reagents) {
        if (inventory->count_item(player, reagent.item_id) < reagent.count) return r(CraftResult::CRAFT_MISSING_REAGENTS);
    }
    if (!inventory->can_store(player, recipe.result_item, recipe.result_max)) return r(CraftResult::CRAFT_INV_FULL);
    return r(CraftResult::CRAFT_OK);
}

void Professions::handle_craft(Session& session, Packet& packet) {
    Player* player = world_.player_of(session);
    const auto recipe_id = packet.payload.read_u32();
    const auto count = packet.payload.read_u8();
    if (!player || !recipe_id || !count) return;
    state(*player);
    auto& cast = player->get_or_add<ProfessionCast>();
    if (cast.kind != ProfessionCast::Kind::none) return send_craft_result(*player, r(CraftResult::CRAFT_BUSY), *recipe_id);
    const auto* recipe = catalog_.recipe(*recipe_id);
    if (!recipe) return send_craft_result(*player, r(CraftResult::CRAFT_UNKNOWN_RECIPE), *recipe_id);
    const auto result = check_craft(*player, *recipe);
    if (result != r(CraftResult::CRAFT_OK)) return send_craft_result(*player, result, *recipe_id);

    cast = ProfessionCast{};
    cast.kind = ProfessionCast::Kind::craft;
    cast.recipe_id = *recipe_id;
    cast.remaining = std::clamp<std::uint32_t>(*count, 1, settings_.max_craft_repeat);  // R19
    start_craft_unit(*player, cast);
}

void Professions::handle_craft_cancel(Session& session, Packet& /*packet*/) {
    Player* player = world_.player_of(session);
    if (!player) return;
    auto* cast = player->get<ProfessionCast>();
    if (cast && cast->kind == ProfessionCast::Kind::craft) interrupt(*player, *cast, "cancelled");
}

void Professions::start_craft_unit(Player& player, ProfessionCast& cast) {
    const auto* recipe = catalog_.recipe(cast.recipe_id);
    cast.ends_at_ms = world_.now_ms() + recipe->cast_ms;
    cast.start = player.position;
    Packet start{Opcode::SMSG_CRAFT_START, {}};
    start.payload.write_u32(recipe->id);
    start.payload.write_u32(recipe->cast_ms);
    start.payload.write_u8(static_cast<std::uint8_t>(cast.remaining));
    world_.send_to(player, std::move(start));
}

void Professions::finish_craft_unit(Player& player, ProfessionCast& cast) {
    const auto* recipe = catalog_.recipe(cast.recipe_id);
    const auto check = check_craft(player, *recipe);
    if (check != r(CraftResult::CRAFT_OK)) {  // R19: the series stops at the first failed requirement
        cast = ProfessionCast{};
        return send_craft_result(player, check, recipe->id);
    }

    auto* inventory = world_.services().get<IInventory>();
    const auto* profession = catalog_.profession(recipe->profession_id);
    auto& learned = state(player).professions[recipe->profession_id];
    const std::uint16_t skill_before = learned.skill;
    const auto color = difficulty(skill_before, recipe->skill_yellow, recipe->skill_green, recipe->skill_grey);
    const auto bonus = catalog_.modifier(ModifierKind::craft_success_pts, player.race_id, player.class_id, *profession);
    const auto chance = craft_success_pct(recipe->base_success_pct, skill_before, recipe->skill_required, bonus);

    const std::uint64_t seed = next_seed();
    Rng rng(seed);
    const bool success = rng.chance_pct(chance);  // R15
    std::uint32_t created = 0, used = 0, lost = 0;
    if (success) {  // R16
        for (const auto& reagent : recipe->reagents) {
            inventory->remove_item(player, reagent.item_id, reagent.count);
            used += reagent.count;
        }
        created = rng.between(recipe->result_min, recipe->result_max);
        inventory->add_item(player, recipe->result_item, created);
        metrics().increment(metric("craft_reagents_consumed_total", recipe->profession_id), used);
        metrics().increment(metric("craft_results_created_total", recipe->profession_id), created);
        world_.events().publish(ItemCrafted{player.guid(), recipe->id, recipe->result_item, created, recipe->level,
                                            static_cast<std::uint8_t>(color)});
    } else {  // R17: half of each material, rounded up
        for (const auto& reagent : recipe->reagents) {
            const auto loss = fail_loss(reagent.count);
            inventory->remove_item(player, reagent.item_id, loss);
            lost += loss;
        }
        metrics().increment(metric("craft_fail_loss_total", recipe->profession_id), lost);
    }
    const double skill_chance = skill_up_chance(skill_before, recipe->skill_yellow, recipe->skill_green, recipe->skill_grey);
    const auto skill_after = try_skill_up(player, recipe->profession_id, success ? skill_chance : skill_chance / 2.0, rng);

    log::info("craft.completed", {{"character_guid", player.guid().counter()},
                                  {"recipe_id", recipe->id},
                                  {"seed", std::to_string(seed)},
                                  {"success", success},
                                  {"success_chance", static_cast<int>(chance)},
                                  {"reagents_used", used},
                                  {"reagents_lost", lost},
                                  {"result_entry", recipe->result_item},
                                  {"result_count", created},
                                  {"skill_before", skill_before},
                                  {"skill_after", skill_after}});
    send_craft_result(player, success ? r(CraftResult::CRAFT_OK) : r(CraftResult::CRAFT_FAILED), recipe->id,
                      success ? recipe->result_item : 0, created, skill_after);

    if (--cast.remaining > 0) {
        start_craft_unit(player, cast);
    } else {
        cast = ProfessionCast{};
    }
}

// -------------------------------------------------------------- casts ---

void Professions::interrupt(Player& player, ProfessionCast& cast, const char* reason) {
    metrics().increment(std::string("craft_cancelled_total.") + reason);
    if (cast.kind == ProfessionCast::Kind::gather) {
        if (GatherNode* target = node(cast.node); target && target->busy_by == player.guid()) target->busy_by = {};
        send_gather_result(player, r(GatherResult::GATHER_INTERRUPTED), cast.node);
    } else if (cast.kind == ProfessionCast::Kind::craft) {
        send_craft_result(player, r(CraftResult::CRAFT_INTERRUPTED), cast.recipe_id);  // R13: nothing consumed
    }
    cast = ProfessionCast{};
}

void Professions::update_cast(Player& player) {
    auto* cast = player.get<ProfessionCast>();
    if (!cast || cast->kind == ProfessionCast::Kind::none) return;
    const bool moved = player.position.map_id != cast->start.map_id || std::abs(player.position.x - cast->start.x) > 0.01f ||
                       std::abs(player.position.y - cast->start.y) > 0.01f;
    if (moved) return interrupt(player, *cast, "moved");
    if (auto* combat = world_.services().get<ICombat>(); combat && combat->in_combat(player)) {
        return interrupt(player, *cast, "combat");
    }
    if (auto* stats = world_.services().get<IUnitStats>(); stats && !stats->is_alive(player)) return interrupt(player, *cast, "dead");
    if (world_.now_ms() < cast->ends_at_ms) return;
    if (cast->kind == ProfessionCast::Kind::gather) {
        finish_gather(player, *cast);
    } else {
        finish_craft_unit(player, *cast);
    }
}

void Professions::regen_vigor(Player& player, std::uint32_t elapsed_ms) {
    auto* s = player.get<ProfessionState>();
    if (!s || !s->initialized) return;
    if (s->vigor >= settings_.max_vigor) {
        s->vigor_regen_ms = 0;
        return;
    }
    s->vigor_regen_ms += elapsed_ms;
    while (s->vigor_regen_ms >= settings_.vigor_regen_ms && s->vigor < settings_.max_vigor) {
        s->vigor_regen_ms -= settings_.vigor_regen_ms;
        ++s->vigor;
    }
}

void Professions::update(std::chrono::milliseconds elapsed) {
    if (!nodes_spawned_) spawn_nodes();  // first tick: 21 is subscribed by now (L5)
    for (auto& [guid, node] : nodes_) {
        if (!node->active && world_.now_ms() >= node->respawn_at_ms) activate(*node);
    }
    const auto ms = static_cast<std::uint32_t>(elapsed.count());
    world_.for_each_player([&](Player& player) {
        regen_vigor(player, ms);
        update_cast(player);
    });
}

}  // namespace tf::s13
