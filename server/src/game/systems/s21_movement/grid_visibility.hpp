// Who sees what (docs/sistemas/21-movimiento-y-visibilidad.md, R12-R23).
//
// Replaces the core's naive IVisibility. Every tracked entity sits in a cell of
// the CellGrid; every player has the set of entities its client knows. When
// something enters a player's radius it gets SMSG_OBJECT_CREATE, when it
// leaves (or disappears) SMSG_OBJECT_DESTROY, and in between one
// SMSG_MOVE_UPDATE per tick while it moves. Like UpdateVisibilityOf and the
// per-player client set of the WoW emulators, recalculated in batches.
#pragma once

#include "game/core/contracts/s21_movement.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/systems/s21_movement/cell_grid.hpp"

#include <chrono>
#include <cstdint>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace tf {
class World;
}

namespace tf::movement {

struct VisibilitySettings {
    float radius = 40.0f;        // tiles: enters the set at this distance or closer
    float leave_margin = 2.0f;   // tiles: leaves the set beyond radius + margin
    float cell_size = 16.0f;     // tiles: 4 x 4 cells per 64 x 64 chunk
    std::chrono::milliseconds update_interval{250};
    float player_speed = 4.0f;   // tiles per second
    float creature_speed = 2.0f;
};

class GridVisibility final : public IVisibility, public IMovement {
public:
    GridVisibility(World& world, VisibilitySettings settings);

    // --- IVisibility ---
    std::vector<Player*> players_near(const Position& position, float radius) override;
    std::vector<Entity*> entities_near(const Position& position, float radius) override;
    void send_to_nearby(const Entity& source, const Packet& packet, bool include_self) override;
    float distance(const Entity& a, const Entity& b) const override;
    void relocate(Entity& entity, const Position& to) override;
    void add_entity(Entity& entity) override;
    void remove_entity(ObjectGuid entity) override;
    bool can_see(const Player& player, ObjectGuid entity) const override;
    void refresh(Entity& entity) override { refresh_around(entity); }

    // --- IMovement ---
    float speed(const Entity& entity) const override;
    void set_speed(Entity& entity, float tiles_per_second) override;
    bool is_moving(const Entity& entity) const override;
    void carry(Player& player, float dx, float dy) override;

    // --- used by the system ---
    // PlayerEnteredWorld: its own SMSG_OBJECT_CREATE first, then everything around.
    void enter_world(Player& player);
    // EntitySpawned: starts tracking a creature (or any entity World stores).
    void track(Entity& entity);
    // PlayerLeavingWorld / EntityDespawned: SMSG_OBJECT_DESTROY to whoever knew it.
    void untrack(ObjectGuid guid);
    bool is_tracked(ObjectGuid guid) const { return tracked_.contains(guid); }

    // A player's input was applied: new position, facing and walking state.
    void move_by_input(Player& player, const Position& to, bool moving);

    // End of the world tick: SMSG_MOVE_UPDATE for what moved, then the
    // visibility batch when its interval has passed.
    void end_tick(std::chrono::milliseconds elapsed);
    std::uint32_t server_tick() const { return server_tick_; }

    // Recalculates now what `player` sees (also used by the batch).
    void update_player(Player& player);

private:
    struct Tracked {
        Entity* external = nullptr;  // only for add_entity(); others are found in World
        CellKey cell;
        bool dirty = false;          // position or facing changed this tick
        bool moving = false;
        bool sent_moving = false;    // what the watchers were told last
        bool server_driven = false;  // last move came from relocate()
        bool queued = false;         // in moved_
        std::chrono::milliseconds look_in{0};  // players only: until it looks around again
        std::unordered_set<ObjectGuid, ObjectGuidHash> watchers;  // players that know it
        std::unordered_set<ObjectGuid, ObjectGuidHash> known;     // players only: what it knows
    };

    Entity* resolve(ObjectGuid guid) const;
    Tracked& start_tracking(Entity& entity, Entity* external);
    void set_position(Entity& entity, Tracked& tracked, const Position& to);
    // Decides whether `viewer` should know `target` (create / destroy).
    void evaluate(Player& viewer, Tracked& viewer_state, Entity& target);
    // Every player near `entity` reconsiders it, and if it is a player, it
    // reconsiders everything around it.
    void refresh_around(Entity& entity);
    void create_for(Player& viewer, Tracked& viewer_state, Entity& target);
    void destroy_for(Player& viewer, Tracked& viewer_state, ObjectGuid target);
    // Entities that came or went without an event.
    void find_lost();
    void look_around(std::chrono::milliseconds elapsed);
    void mark_moved(ObjectGuid guid, Tracked& tracked);
    void send_move_updates();
    Packet object_create(const Entity& entity) const;
    bool is_ghost(const Entity& entity) const;

    World& world_;
    VisibilitySettings settings_;
    CellGrid grid_;
    std::unordered_map<ObjectGuid, Tracked, ObjectGuidHash> tracked_;
    std::vector<ObjectGuid> moved_;  // the ones send_move_updates() has to look at
    std::size_t externals_ = 0;      // tracked ones that World does not store
    std::uint32_t batches_ = 0;
    std::chrono::milliseconds since_batch_{0};
    std::uint32_t server_tick_ = 0;
};

}  // namespace tf::movement
