// Reputation with the factions of the lore (docs/sistemas/16, R35-R42).
//
// Like character_reputation in the WoW emulators: one integer per faction and
// character; the tier ("Neutral", "Amigo"...) is always computed from the
// value with the thresholds of the data, never stored (R36).
#pragma once

#include "game/core/character_store.hpp"
#include "game/core/contracts/s16_quests.hpp"
#include "game/core/entity.hpp"

#include <nlohmann/json.hpp>

#include <cstdint>
#include <map>
#include <string>
#include <vector>

namespace tf {
class World;
struct CreatureKilled;
}  // namespace tf

namespace tf::s16 {

enum class RepKind : std::uint8_t { capital, major, neutral };

struct RepFaction {
    std::uint32_t id = 0;
    std::string name;
    RepKind kind = RepKind::neutral;
    Faction side = Faction::none;
    std::uint8_t race_id = 0;        // capitals: the race whose home it is
    std::int32_t spillover_pct = 0;  // R38
};

struct RepTier {
    std::uint8_t tier = 0;
    std::int32_t min_value = 0;
    std::string name;
};

// Start values by relation to the character (R35).
struct RepStart {
    std::int32_t own_capital = 0, same_side_capital = 0, enemy_capital = 0;
    std::int32_t own_major = 0, enemy_major = 0, neutral = 0;
};

struct KillReputation {
    std::uint32_t creature_entry = 0;
    std::uint32_t faction_id = 0;  // 0 = the killer's own major faction
    std::int32_t value = 0;
};

// server/data/s16_quests/reputation.json, read-only after install.
struct ReputationData {
    std::int32_t min_value = -42000;
    std::int32_t max_value = 42999;
    std::vector<RepTier> tiers;  // sorted by min_value
    std::vector<RepFaction> factions;
    RepStart start;
    std::vector<KillReputation> kills;

    bool load(const nlohmann::json& data, std::string& error);
    const RepFaction* faction(std::uint32_t id) const;
    const RepTier& tier_of(std::int32_t value) const;
    std::int32_t start_value(const RepFaction& faction, const Player& player) const;
    // Factions the player sees in the list (own side, neutral and the enemy major).
    bool visible_for(const RepFaction& faction, const Player& player) const;
    // R39: only factions of no side or of the player's side can change.
    bool can_change(const RepFaction& faction, const Player& player) const;
};

enum class RepSource : std::uint8_t { quest, kill, battle, spillover, other };
const char* rep_source_name(RepSource source);

// The character's standings (component).
struct ReputationState : Component {
    bool initialized = false;  // start values filled (R35)
    std::map<std::uint32_t, std::int32_t> standing;
    std::uint32_t watched = 0;  // R42
};

constexpr std::uint8_t kRepFlagVisible = 1;
constexpr std::uint8_t kRepFlagWatched = 2;

class ReputationService final : public IReputation {
public:
    ReputationService(World& world, ReputationData data);

    // --- IReputation ---
    std::int32_t reputation(const Player& player, std::uint32_t faction_id) const override;
    void modify_reputation(Player& player, std::uint32_t faction_id, std::int32_t delta) override;
    std::string tier_name(std::int32_t value) const override;

    // Applies a change with its source; returns the delta really applied
    // (after caps). Spills over to the sibling capitals (R38) unless the
    // source is already a spillover.
    std::int32_t change(Player& player, std::uint32_t faction_id, std::int32_t delta, RepSource source);

    const ReputationData& data() const { return data_; }
    ReputationState& state(Player& player);  // fills the start values on first use

    void register_handlers();
    void subscribe_events();
    void send_list(Player& player);
    CharacterPart character_part() const;

private:
    void on_creature_killed(const CreatureKilled& event);

    World& world_;
    ReputationData data_;
};

}  // namespace tf::s16
