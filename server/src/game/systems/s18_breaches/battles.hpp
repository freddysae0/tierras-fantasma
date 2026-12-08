// The battle cycle of the Brechas (docs/sistemas/18-brechas-y-jcj.md, R1-R33).
//
//   open ──(5 min before the bell)──> locked ──(bell)──> resolving ──> published ──> next cycle
//
// - open: players choose a Brecha and a side (CMSG_BATTLE_CHOOSE). Choices live
//   in memory (one source of truth, the world thread) and are written to the
//   DB at once (R10). Supplies leave the bags (IInventory::remove_item).
// - locked: the world thread flips the state first (a late choice in the same
//   tick already sees `locked`), then a DB job writes the snapshot (R14).
// - resolving: a DB job reads the snapshot, runs the pure formula, and writes
//   results, rewards, Brecha states and the chronicle in ONE transaction
//   (R15-R18). The tick never waits for it.
// - published: back on the world thread, the Brechas change hands in memory,
//   everyone gets SMSG_BATTLE_RESULT, BreachBattleResolved is published and
//   rewards are delivered to online participants (offline ones when they show up).
#pragma once

#include "game/core/contracts/s18_breaches.hpp"
#include "game/systems/s18_breaches/content.hpp"
#include "game/systems/s18_breaches/honor.hpp"
#include "game/systems/s18_breaches/repository.hpp"
#include "game/systems/s18_breaches/schedule.hpp"

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace tf {
class World;
class Session;
struct Packet;
}  // namespace tf

namespace tf::breaches {

struct BattleSettings {
    ScheduleSettings schedule;
    std::int64_t lock_seconds = 300;
    std::vector<int> warning_minutes{30, 15, 5};
    std::uint8_t min_level = 10;
    std::uint64_t choice_cooldown_ms = 10'000;
    std::uint64_t state_cooldown_ms = 5'000;
    std::uint64_t chronicle_cooldown_ms = 2'000;
    std::int64_t min_online_seconds = 600;
    std::uint32_t chronicle_history = 28;
    std::uint64_t world_seed = 0;  // 0 = ITerrain seed of map 0
};

enum class CycleStatus : std::uint8_t { open = 0, locked = 1, resolving = 2, published = 3 };  // = BattleStatus

struct Choice {
    std::uint64_t guid = 0;
    std::uint32_t account_id = 0;
    std::uint32_t brecha_id = 0;
    Side side = Side::defense;
    DruidMode mode = DruidMode::none;
    Faction faction = Faction::none;
    std::uint8_t level = 1;
    std::uint8_t class_id = 0;
    std::uint8_t race_id = 0;
    std::int64_t power = 0;
    std::vector<std::uint32_t> supplies;  // item ids taken out of the bags
    std::int64_t chosen_at = 0;
};

class BreachBattles final : public IBreaches {
public:
    BreachBattles(World& world, std::shared_ptr<const BreachContent> content, BattleSettings settings,
                  std::shared_ptr<HonorService> honor, std::function<std::int64_t()> clock);

    // Startup (install): Brecha rows, the current cycle and its choices.
    void load(db::Database& db);
    void register_handlers();
    void update();

    // --- IBreaches ---
    std::vector<BreachInfo> brechas() const override;
    Faction owner(std::uint32_t brecha_id) const override;
    std::uint32_t current_battle_id() const override { return cycle_.battle_id; }
    void replay_battle(std::uint32_t battle_id, std::function<void(bool found, bool match)> done) override;

    // For tests and the GM tools.
    CycleStatus status() const { return cycle_.status; }
    std::int64_t bell_at() const { return cycle_.bell_at; }
    const Choice* choice_of(ObjectGuid player) const;
    std::uint32_t last_published_battle() const { return last_published_; }

private:
    struct Cycle {
        std::uint32_t battle_id = 0;
        std::int64_t bell_at = 0;
        CycleStatus status = CycleStatus::published;
        std::set<int> warnings_sent;
    };
    struct ResolveResult;

    std::int64_t now() const { return clock_(); }
    void start_cycle(std::int64_t now);
    void lock_cycle(std::int64_t now);
    void resolve_cycle(std::int64_t now);
    void on_resolved(const ResolveResult& result);
    void send_warnings(std::int64_t now);
    void track_presence(std::int64_t now);
    void deliver_pending(std::uint64_t guid);

    void handle_state_query(Session& session, Packet& packet);
    void handle_choose(Session& session, Packet& packet);
    void handle_cancel(Session& session, Packet& packet);
    void handle_chronicle(Session& session, Packet& packet);
    void handle_opt_in(Session& session, Packet& packet);

    void send_state(Player& player);
    void send_choice_result(Player& player, std::uint8_t result);
    bool can_attack(const BrechaState& brecha, Faction faction) const;
    std::uint8_t estimate(std::uint32_t count) const;
    void return_supplies(Player& player, const std::vector<std::uint32_t>& items);
    void persist_choice(const Choice& choice);
    std::uint64_t world_seed() const;

    World& world_;
    std::shared_ptr<const BreachContent> content_;
    BattleSettings settings_;
    BellSchedule schedule_;
    std::shared_ptr<HonorService> honor_;
    std::function<std::int64_t()> clock_;

    std::map<std::uint32_t, BrechaState> brechas_;
    Cycle cycle_;
    bool started_ = false;
    std::uint32_t max_battle_id_ = 0;
    std::uint32_t last_published_ = 0;
    std::unordered_map<std::uint64_t, Choice> choices_;
    std::unordered_map<std::uint64_t, std::uint64_t> last_choice_ms_, last_state_ms_, last_chronicle_ms_;
    std::unordered_map<std::uint64_t, std::int64_t> online_since_;
    std::unordered_set<std::uint64_t> delivering_;
    std::vector<BrechaOutcome> last_summary_;  // of last_published_
};

}  // namespace tf::breaches
