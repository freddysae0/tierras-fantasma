// Honor (IHonor) and world PvP kills (docs/sistemas/18-brechas-y-jcj.md, R35, R38-R44).
//
// Honorable kill = victim of the other faction, not gray for the killer, not
// just resurrected. Diminishing returns per victim in 24 h (100/75/50/25/0 %),
// a daily cap of distinct victims, and kill-trading detection: when two
// characters kill each other more than 10 times in 24 h, honor between them
// stops and PvpKillTradeSuspected is published (19 turns it into an alert).
#pragma once

#include "game/core/contracts/s18_breaches.hpp"
#include "game/core/entity.hpp"
#include "game/systems/s18_breaches/content.hpp"

#include <cstdint>
#include <deque>
#include <functional>
#include <string>
#include <unordered_map>

namespace tf {
class World;
}

namespace tf::breaches {

// Per-character PvP data (table character_pvp).
struct PvpState : Component {
    std::uint32_t honor_total = 0;
    std::uint32_t honor_season = 0;
    std::uint32_t honorable_kills_total = 0;
    std::uint32_t dishonorable_kills_total = 0;
    bool show_in_chronicle = false;
};

enum class HonorReason : std::uint8_t { none = 0, battle = 1, kill = 2, dishonor = 3, other = 4 };  // = HonorSource

// What the kill rules decide for one kill; pure, so it is easy to test.
struct KillVerdict {
    std::uint32_t percent = 0;  // of kill_base: 100, 75, 50, 25 or 0
    std::uint32_t dr_step = 0;  // previous kills of this victim in 24 h
    bool trade_blocked = false;
    bool trade_alert = false;   // first kill above the threshold
    std::uint32_t pair_kills = 0;
};

class KillLedger {
public:
    struct Record {
        std::uint64_t killer = 0;
        std::uint64_t victim = 0;
        std::int64_t at = 0;
        std::uint32_t percent = 0;  // > 0: it gave honor
    };

    // Decides and records a kill at `now`.
    KillVerdict record(const HonorData& rules, std::uint64_t killer, std::uint64_t victim, std::int64_t now);
    void add(const Record& r) { records_.push_back(r); }
    std::uint32_t kills_today(std::uint64_t killer, std::int64_t now) const;

private:
    void forget_older_than(std::int64_t limit);
    std::deque<Record> records_;
};

class HonorService final : public IHonor {
public:
    HonorService(World& world, const BreachContent& content, std::function<std::int64_t()> clock);

    // --- IHonor ---
    std::uint32_t honor(const Player& player) const override;
    void add_honor(Player& player, std::uint32_t amount) override;
    std::uint32_t season_honor(const Player& player) const override;
    std::uint32_t honorable_kills(const Player& player) const override;

    // --- used by the system ---
    void give(Player& player, std::uint32_t amount, HonorReason reason, const std::string& victim_name = {},
              std::uint32_t dr_percent = 0);
    void on_player_died(ObjectGuid victim, ObjectGuid killer);
    void on_player_resurrected(ObjectGuid player);
    void on_creature_killed(ObjectGuid creature, std::uint32_t entry, ObjectGuid killer);
    void set_chronicle_opt_in(Player& player, bool enabled);
    void send_chronicle_opt_in(const Player& player);
    void load_recent_kills();  // once, after the clock is known
    void send_update(Player& player, std::int32_t delta, HonorReason reason, const std::string& victim_name,
                     std::uint32_t dr_percent);
    void persist(const Player& player);

    KillLedger& ledger() { return ledger_; }

private:
    World& world_;
    const BreachContent& content_;
    std::function<std::int64_t()> clock_;
    KillLedger ledger_;
    std::unordered_map<std::uint64_t, std::int64_t> resurrected_at_;
    std::unordered_map<std::uint64_t, std::uint64_t> last_opt_in_ms_;
};

}  // namespace tf::breaches
