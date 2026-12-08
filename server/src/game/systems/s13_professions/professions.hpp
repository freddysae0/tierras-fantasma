// System 13 · Professions and crafting (docs/sistemas/13-profesiones-y-fabricacion.md).
//
//   learning   CMSG_LEARN_PROFESSION / CMSG_LEARN_RECIPE at a trainer (IMoney pays),
//              CMSG_UNLEARN_PROFESSION; at most 2 primary professions.
//   gathering  nodes placed by seed (ITerrain regions or data areas), shown by 21
//              as OBJECT_GAMEOBJECT; CMSG_GATHER is a cast that costs Vigor.
//   crafting   CMSG_CRAFT is a cast per unit (up to 20); seeded success roll,
//              half the materials lost on failure, colour-based skill-ups.
//
// Every roll uses a seeded generator and the seed goes to the log, so a craft
// or a gather can be replayed.
#pragma once

#include "common/packet.hpp"
#include "game/core/character_store.hpp"
#include "game/core/contracts/s13_professions.hpp"
#include "game/systems/s13_professions/catalog.hpp"
#include "game/systems/s13_professions/rules.hpp"

#include <chrono>
#include <cstdint>
#include <map>
#include <memory>
#include <unordered_map>

namespace tf {
class World;
class Session;
}

namespace tf::s13 {

struct Settings {
    std::uint8_t realm_game_version = 1;  // 1 = v0.1
    std::uint16_t max_vigor = 100;
    std::uint32_t vigor_regen_ms = 360'000;  // one point every 6 minutes
    float gather_range = 2.0f;   // tiles, edge to edge
    float trainer_range = 4.0f;  // tiles, centre to centre (R3)
    float station_range = 3.0f;  // tiles, centre to centre (R12)
    std::uint32_t max_craft_repeat = 20;
    std::uint64_t rng_seed = 0;  // 0 = random at startup
};

struct LearnedProfession {
    std::uint16_t skill = 1;
    std::uint16_t max_skill = 75;
    std::uint8_t rank = 1;
    std::int64_t learned_at = 0;
};

// What a character knows (saved by the CharacterPart).
struct ProfessionState : Component {
    std::map<std::uint32_t, LearnedProfession> professions;
    std::map<std::uint32_t, std::int64_t> recipes;  // recipe_id -> learned_at
    std::uint16_t vigor = 0;
    std::uint32_t vigor_regen_ms = 0;  // progress towards the next point
    bool initialized = false;          // false until loaded or first used (then full Vigor)
};

// The cast in progress (gathering or one unit of a craft). Not saved.
struct ProfessionCast : Component {
    enum class Kind : std::uint8_t { none, gather, craft };
    Kind kind = Kind::none;
    ObjectGuid node;
    std::uint32_t recipe_id = 0;
    std::uint32_t remaining = 0;  // craft units left, this one included
    std::uint64_t ends_at_ms = 0;
    Position start;
};

// A gathering node: an entity that World does not store (21 shows it).
class GatherNode : public Entity {
public:
    using Entity::Entity;
    std::uint32_t node_type = 0;
    std::uint8_t charges = 0;
    bool active = false;
    std::uint64_t respawn_at_ms = 0;
    std::uint32_t spawn_count = 0;
    ObjectGuid busy_by;  // player gathering it right now
};

class Professions final : public IProfessions {
public:
    Professions(World& world, Settings settings, Catalog catalog);

    // --- IProfessions ---
    std::uint16_t skill(const Player& player, std::uint32_t skill_id) const override;
    bool knows_recipe(const Player& player, std::uint32_t recipe_id) const override;
    std::uint16_t vigor(const Player& player) const override;
    std::vector<GatherNodeInfo> gather_nodes(std::uint32_t map_id) const override;
    bool is_battle_supply(std::uint32_t item_id) const override;

    // --- opcode handlers ---
    void handle_learn_profession(Session& session, Packet& packet);
    void handle_unlearn_profession(Session& session, Packet& packet);
    void handle_learn_recipe(Session& session, Packet& packet);
    void handle_gather(Session& session, Packet& packet);
    void handle_craft(Session& session, Packet& packet);
    void handle_craft_cancel(Session& session, Packet& packet);

    void on_enter_world(Player& player);
    void update(std::chrono::milliseconds elapsed);

    CharacterPart make_character_part();

    const Catalog& catalog() const { return catalog_; }
    const Settings& settings() const { return settings_; }
    ProfessionState& state(Player& player);
    GatherNode* node(ObjectGuid guid);

private:
    void spawn_nodes();
    void activate(GatherNode& node);
    void deplete(GatherNode& node);

    std::uint8_t check_gather(Player& player, const GatherNode& node) const;
    void finish_gather(Player& player, ProfessionCast& cast);
    std::uint8_t check_craft(Player& player, const RecipeInfo& recipe) const;
    void start_craft_unit(Player& player, ProfessionCast& cast);
    void finish_craft_unit(Player& player, ProfessionCast& cast);
    void interrupt(Player& player, ProfessionCast& cast, const char* reason);
    void update_cast(Player& player);
    void regen_vigor(Player& player, std::uint32_t elapsed_ms);

    // Rolls +1 skill (R10/R11) and sends SMSG_SKILL_UPDATE. Returns the new skill.
    std::uint16_t try_skill_up(Player& player, std::uint32_t profession_id, double chance, Rng& rng);
    bool near_trainer(const Player& player, ObjectGuid trainer, std::uint32_t profession_id, std::uint8_t* max_rank) const;
    bool near_station(const Player& player, const std::string& station) const;
    bool has_item(const Player& player, std::uint32_t item_id) const;
    std::uint64_t next_seed();

    void send_skill_update(Player& player, std::uint32_t profession_id);
    void send_learn_result(Player& player, std::uint8_t result, std::uint32_t profession_id, std::uint8_t rank,
                           const std::vector<std::uint32_t>& recipes = {});
    void send_gather_result(Player& player, std::uint8_t result, ObjectGuid node,
                            const std::vector<std::pair<std::uint32_t, std::uint32_t>>& items = {});
    void send_craft_result(Player& player, std::uint8_t result, std::uint32_t recipe_id, std::uint32_t item_id = 0,
                           std::uint32_t count = 0, std::uint16_t skill_after = 0);

    World& world_;
    Settings settings_;
    Catalog catalog_;
    std::unordered_map<ObjectGuid, std::unique_ptr<GatherNode>, ObjectGuidHash> nodes_;
    bool nodes_spawned_ = false;
    std::uint64_t base_seed_ = 0;
    std::uint64_t action_counter_ = 0;
};

}  // namespace tf::s13
