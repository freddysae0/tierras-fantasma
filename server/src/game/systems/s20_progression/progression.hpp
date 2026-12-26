// Achievements, titles and statistics of a character (docs/sistemas/20-progresion-extra.md).
//
// Everything is fed by server events (R3): a CreatureKilled moves the
// kill_creature criteria, a LevelUp the reach_level ones, and so on. When the
// criteria of an achievement are met, it is earned once (R5), its reward
// title is granted and the player (and maybe the people around and the guild)
// is told (R6). The client never sends progress.
#pragma once

#include "common/packet.hpp"
#include "common/session.hpp"
#include "game/core/character_store.hpp"
#include "game/core/contracts/s20_progression.hpp"
#include "game/core/entity.hpp"
#include "game/systems/s20_progression/catalog.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>

namespace tf {
class World;
class EventBus;
}

namespace tf::s20 {

inline constexpr std::size_t kStatCount = static_cast<std::size_t>(StatisticId::STAT_HONOR_EARNED) + 1;
using StatArray = std::array<std::uint32_t, kStatCount>;

struct EarnedAchievement {
    std::int64_t earned_at = 0;
    std::uint32_t season_id = 0;
};

struct OwnedTitle {
    std::int64_t earned_at = 0;
    std::string source_ref;
};

// The component of each character (loaded and saved by the CharacterPart).
struct ProgressionState : Component {
    std::map<std::uint32_t, EarnedAchievement> achievements;
    std::map<std::uint32_t, std::uint32_t> criteria;  // criteria id -> counter
    std::map<std::uint32_t, OwnedTitle> titles;
    std::uint32_t active_title = 0;
    bool show_in_chat = false;
    bool hide_public = true;   // R20: hidden outside the game by default
    bool hide_ingame = false;
    StatArray stats{};                                // lifetime
    std::map<std::uint32_t, StatArray> season_stats;  // season id -> counters of that season

    // Not saved.
    std::set<std::uint32_t> dirty_criteria;        // to send in the next SMSG_CRITERIA_UPDATE
    std::uint64_t next_criteria_flush_ms = 0;
    std::unordered_map<std::uint16_t, std::uint64_t> next_allowed_ms;  // rate limit per opcode

    std::uint32_t stat(StatisticId id) const { return stats[static_cast<std::size_t>(id)]; }
};

struct Settings {
    std::uint32_t leaderboard_interval_s = 3600;
    std::uint32_t page_size = 25;
    float announce_radius = 20.0f;
    std::uint32_t criteria_flush_ms = 1000;
    bool save_on_achievement = true;
};

// What caused a criteria update. A battle lets a realm first go to every
// participant of that same battle (R9).
struct EventContext {
    std::uint64_t battle_id = 0;
};

// One participant of a resolved Brecha battle (read from 18's results).
struct BattleCredit {
    std::uint64_t guid = 0;
    bool won = false;
    bool flipped = false;  // won a Brecha that changed hands
    std::uint32_t honor = 0;
};

// True (and nothing else happens) if `opcode` came sooner than `interval_ms`
// after the last accepted one of this character.
bool rate_limited(ProgressionState& state, Opcode opcode, std::uint64_t now_ms, std::uint64_t interval_ms);

class Progression final : public IProgression {
public:
    Progression(World& world, Settings settings, std::shared_ptr<const Catalog> catalog);

    // --- IProgression ---
    bool has_achievement(const Player& player, std::uint32_t achievement_id) const override;
    std::uint32_t achievement_points(const Player& player) const override;
    bool has_title(const Player& player, std::uint32_t title_id) const override;
    std::uint32_t active_title(const Player& player) const override;
    bool show_title_in_chat(const Player& player) const override;
    bool grant_title(Player& player, std::uint32_t title_id, std::string_view source_ref) override;
    std::uint32_t statistic(const Player& player, StatisticId stat) const override;

    // Subscribes to every event that moves a criterion or a statistic.
    void subscribe(EventBus& events);

    // --- the engine ---
    // Counted criteria: adds `amount` to the criteria of (type, target) and (type, any).
    void count(Player& player, CriteriaType type, std::uint32_t target, std::uint32_t amount, EventContext context = {});
    // Value criteria: keeps the highest value seen.
    void set_value(Player& player, CriteriaType type, std::uint32_t target, std::uint32_t value);
    // Lifetime statistic and, inside a season, its season counter.
    void add_stat(Player& player, StatisticId stat, std::uint32_t amount);
    // Brecha battle credit for an online participant.
    void credit_battle(Player& player, const BattleCredit& credit, std::uint64_t battle_id);
    // Removes a title (GM, R14). False if the player does not have it.
    bool revoke_title(Player& player, std::uint32_t title_id);

    // R7 on entering the world, then the lists to the client.
    void on_enter_world(Player& player);
    // Re-evaluates every not-earned achievement with the data already stored.
    std::size_t backfill(Player& player);

    // Batched SMSG_CRITERIA_UPDATE (at most once per criteria_flush_ms per player).
    void update();

    // --- opcode handlers ---
    void handle_achievement_list_query(Session& session, Packet& packet);
    void handle_set_title(Session& session, Packet& packet);
    void handle_set_privacy(Session& session, Packet& packet);
    void handle_statistics_query(Session& session, Packet& packet);

    // Realm firsts already granted (R9), loaded at startup.
    void load_realm_firsts(db::Database& db);

    CharacterPart make_character_part();
    ProgressionState& state(Player& player);
    const Catalog& catalog() const { return *catalog_; }
    const Settings& settings() const { return settings_; }
    World& world() { return world_; }

    // Unix seconds (seasons, earned_at). Tests replace it to travel in time.
    std::function<std::int64_t()> clock;
    std::uint32_t current_season_id() const;

private:
    void advance_criteria(Player& player, ProgressionState& state, const Criteria& criteria, std::uint32_t amount,
                          bool is_value, const EventContext& context);
    void try_complete(Player& player, ProgressionState& state, const Achievement& achievement, const EventContext& context);
    void earn(Player& player, ProgressionState& state, const Achievement& achievement, const EventContext& context);
    void announce(const Player& player, const Achievement& achievement, std::int64_t earned_at);
    static Packet title_packet(const Player& player, const ProgressionState& state);
    void broadcast_title(const Player& player, const ProgressionState& state);
    void send_all_achievements(Player& to, const Player& about, const ProgressionState& state);
    void send_criteria(Player& to, const ProgressionState& state, const std::set<std::uint32_t>& ids);
    void send_known_titles(Player& player, const ProgressionState& state);
    void send_privacy(Player& player, const ProgressionState& state);
    void credit_offline_battles(std::vector<BattleCredit> credits);
    void on_battle_resolved(std::uint64_t battle_id);
    Player* player_in_world(Session& session);

    World& world_;
    Settings settings_;
    std::shared_ptr<const Catalog> catalog_;
    std::unordered_map<std::uint32_t, std::uint64_t> realm_firsts_;  // achievement -> battle id (0 = none)
    std::unordered_set<std::uint64_t> dirty_players_;
};

}  // namespace tf::s20
