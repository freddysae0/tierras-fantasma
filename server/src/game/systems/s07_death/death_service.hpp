// The death cycle of docs/sistemas/07-muerte-y-resurreccion.md, as in WoW:
//
//   alive --kill_player--> corpse --CMSG_REPOP_REQUEST / 6 min--> ghost at the graveyard
//   ghost --CMSG_RECLAIM_CORPSE (<= 3 tiles)--> alive (50 % health and mana)
//   ghost --CMSG_SPIRIT_HEALER_ACTIVATE--> alive at the graveyard (+25 % durability, Debilidad del retorno)
//   corpse/ghost --request_resurrect + CMSG_RESURRECT_RESPONSE--> alive where the corpse lies
//
// Every state change happens on the world thread inside one handler, so two
// competing actions in the same tick (accept a resurrection and reclaim the
// corpse) cannot both apply: the second one finds the player alive.
#pragma once

#include "game/core/contracts/s07_death.hpp"
#include "game/systems/s07_death/death_data.hpp"

#include <optional>
#include <vector>

namespace tf {
class World;
struct Packet;
}  // namespace tf

namespace tf::death {

class DeathService final : public IDeath {
public:
    DeathService(World& world, DeathConfig config, std::vector<Graveyard> graveyards);

    // --- IDeath ---
    void kill_player(Player& player, ObjectGuid killer) override;
    bool is_ghost(const Player& player) const override;
    std::optional<Position> corpse_position(const Player& player) const override;
    void resurrect(Player& player, float health_fraction) override;
    State death_state(const Player& player) const override;
    bool request_resurrect(Player& target, const Player& caster, std::uint32_t spell_id, float health_fraction,
                           float mana_fraction) override;
    float movement_speed_multiplier(const Player& player) const override;
    float primary_stat_multiplier(const Player& player) const override;
    float damage_done_multiplier(const Player& player) const override;
    bool is_protected_from_players(const Player& player) const override;
    void break_return_breath(Player& player) override;

    // --- client requests (opcode handlers) ---
    void handle_repop(Player& player);
    void handle_reclaim_corpse(Player& player);
    void handle_spirit_healer(Player& player, ObjectGuid npc);
    void handle_resurrect_response(Player& player, ObjectGuid caster, bool accept);

    // --- world hooks ---
    void update(std::uint64_t elapsed_ms);
    void on_entered_world(Player& player);

    // Graveyard where `player` would appear if it released at `from` (R4):
    // 22's generated graveyards first (ITerrain::nearest_poi), else the data file.
    std::optional<Position> graveyard_for(const Player& player, const Position& from) const;
    const DeathConfig& config() const { return config_; }

private:
    void release_spirit(Player& player, DeathComponent& death);
    // In a dungeon there is no graveyard: back to life at its start (25). False outside one.
    bool return_in_dungeon(Player& player, DeathComponent& death);
    void revive(Player& player, DeathComponent& death, const Position& at, float health_fraction,
                float mana_fraction, ResurrectSource source);
    void move_to(Player& player, const Position& destination);
    bool walkable(const Position& position) const;
    Faction graveyard_faction(const Graveyard& graveyard) const;
    bool is_spirit_healer(const Creature& creature) const;
    void spawn_spirit_healers();
    std::vector<Position> graveyards_on_map(std::uint32_t map_id) const;
    void set_weakness(Player& player, DeathComponent& death, std::uint64_t duration_ms);
    void send_failure(const Player& player, DeathActionError error, std::uint32_t wait_ms = 0);
    void send_corpse_location(const Player& player, const DeathComponent& death);

    World& world_;
    DeathConfig config_;
    std::vector<Graveyard> graveyards_;
    bool spirit_healers_spawned_ = false;
};

const char* killer_type_name(KillerType type);

}  // namespace tf::death
