// System 25 · Dungeons (docs/sistemas/25-mazmorras.md): the copies, who is in
// each one and what happens there. A copy is a map of system 22 with creatures
// of system 08; it belongs to a group, or to a player without one.
#pragma once

#include "common/opcodes.hpp"
#include "common/packet.hpp"
#include "game/core/character_store.hpp"
#include "game/core/contracts/s25_dungeons.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s25_dungeons/dungeon_data.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace tf {
class World;
}

namespace tf::s25 {

struct DungeonSettings {
    std::string folder = "s25_dungeons";
    std::uint32_t max_copies = 100;
    std::uint32_t max_new_copies_per_hour = 5;
    std::uint64_t empty_ms = 30 * 60'000;
    std::uint64_t kick_ms = 60'000;
    std::uint64_t seal_ms = 3'000;
    float entrance_range = 3.0f;
};

// What the players read (server/data/s25_dungeons/rules/texts.json).
struct DungeonTexts {
    std::string leave_group, waiting, your_turn;
};

// A character and dungeons. The first block is saved (persistence.cpp).
struct DungeonPresence : Component {
    std::uint64_t copy_id = 0;  // the copy it is in, or was in when it left the game; 0 = none
    std::uint32_t dungeon_id = 0;
    Position exit;              // the entrance it used
    std::map<std::uint64_t, std::int64_t> entered;  // copies of the last hour -> unix seconds

    std::uint32_t offered = 0;             // dungeon whose entrance it stands at
    std::vector<std::uint8_t> last_offer;  // to send it again only if it changes
    std::optional<std::uint64_t> kick_at_ms;
    bool state_pending = false;            // SMSG_DUNGEON_STATE goes out this tick
};

class Dungeons final : public IDungeons {
public:
    Dungeons(World& world, DungeonSettings settings, GroupSizeRules sizes, DungeonTexts texts,
             std::vector<Dungeon> dungeons);

    // --- IDungeons ---
    std::uint32_t dungeon_of_map(std::uint32_t map_id) const override;
    std::optional<Position> exit_for(const Player& player) const override;
    std::optional<Position> respawn_for(const Player& player) const override;
    bool can_return(const Player& player) const override;
    float damage_multiplier(const Entity& creature) const override;
    float mechanic_multiplier(const Entity& creature) const override;

    // --- client requests ---
    void handle_enter(Player& player, std::uint32_t dungeon_id);
    void handle_leave(Player& player);
    void handle_reset(Player& player, std::uint32_t dungeon_id);

    // --- world events ---
    void on_entered_world(Player& player);
    void on_leaving_world(Player& player);
    void on_map_changed(Player& player);
    void on_group_changed(std::uint32_t group_id);
    void on_entered_combat(ObjectGuid unit);
    void on_creature_killed(const CreatureKilled& event);
    void on_player_died(ObjectGuid player);
    void update();

    std::size_t open_copies() const { return copies_.size(); }

private:
    struct BossState {
        ObjectGuid guid;
        bool killed = false;
        std::optional<std::uint64_t> fighting_since_ms;
        bool sealed = false;
    };
    struct Copy {
        std::uint32_t map_id = 0;
        std::uint64_t id = 0;
        std::uint32_t dungeon_id = 0;
        std::uint32_t group_id = 0;   // 0 = only of its owner
        ObjectGuid owner;             // the leader of the group, or the player without one
        std::vector<ObjectGuid> inside;  // in order of arrival
        std::vector<ObjectGuid> creatures;
        std::vector<BossState> bosses;   // in the order of the data
        std::string respawn_mark = "start";
        DoorSet closed = 0;              // by progress; the seals of a fight are apart
        DoorSet shown = 0;               // what the map has now
        std::uint64_t opened_ms = 0;
        std::uint64_t empty_since_ms = 0;
        std::uint32_t deaths = 0;
    };
    struct Loaded {
        Dungeon data;
        std::optional<Floors> floors;  // nullopt = it cannot be played (already logged)
    };
    struct Waiting {  // R27: no room for more copies
        ObjectGuid player;
        std::uint32_t dungeon_id = 0;
        std::uint64_t turn_ends_ms = 0;  // 0 = not its turn yet
    };

    void load();
    Loaded* find_dungeon(std::uint32_t dungeon_id);
    const Loaded* find_dungeon(std::uint32_t dungeon_id) const;
    Copy* copy_at(std::uint32_t map_id);
    const Copy* copy_at(std::uint32_t map_id) const;
    // The copy the player would go into.
    Copy* copy_for(const Player& player, std::uint32_t dungeon_id);
    bool may_stay(const Player& player, const Copy& copy) const;

    DungeonResult why_not_enter(Player& player, const Loaded* dungeon) const;
    bool at_entrance(const Player& player, const Dungeon& dungeon) const;
    Copy* open(const Player& player, Loaded& dungeon);
    bool populate(Copy& copy, const Dungeon& dungeon);
    void close(std::uint32_t map_id, const char* reason);
    std::uint32_t free_map(std::uint32_t dungeon_id) const;

    void arrive(Player& player, Copy& copy);
    void depart(const Player& player, Copy& copy);
    void take_out(Player& player, const char* reason);
    void teleport(Player& player, const Position& to);
    bool take_turn(Player& player, std::uint32_t dungeon_id);
    void update_queue();

    void update_bosses(Copy& copy, Loaded& dungeon);
    void apply_doors(Copy& copy, Loaded& dungeon);
    void free_from_doors(Copy& copy, const Loaded& dungeon);
    void update_kicks(Copy& copy);
    int group_size(const Copy& copy) const;
    void scale_to_group(Creature& creature, int players);

    void update_offer(Player& player);
    void send_result(const Player& player, std::uint32_t dungeon_id, DungeonResult result);
    void send_state(Player& player);
    // In the system chat, with the number in place of `what` ("{seconds}").
    void tell(Player& player, std::string text, std::string_view what, std::uint64_t number);
    void ask_for_state(const Copy& copy);
    void prune_entries(DungeonPresence& presence) const;

    World& world_;
    DungeonSettings settings_;
    GroupSizeRules sizes_;
    DungeonTexts texts_;
    std::map<std::uint32_t, Loaded> dungeons_;
    std::map<std::uint32_t, Copy> copies_;  // by map id
    std::vector<Waiting> waiting_;          // first come, first served
    std::uint32_t next_pack_ = 0;
    std::uint32_t next_copy_ = 0;
    std::uint64_t next_check_ms_ = 0;
    std::uint64_t next_slow_check_ms_ = 0;
    bool loaded_ = false;
};

CharacterPart make_character_part();

}  // namespace tf::s25
