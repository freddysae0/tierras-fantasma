// SQL of the battle tables (server/sql/characters/18_001_breaches.sql).
// Plain functions over a Database: they run inside DbWorker jobs, never on
// the world thread.
#pragma once

#include "common/db/database.hpp"
#include "game/systems/s18_breaches/formula.hpp"

#include <cstdint>
#include <optional>
#include <vector>

namespace tf::breaches {

// Live state of a Brecha (table brecha).
struct BrechaState {
    std::uint32_t brecha_id = 0;
    std::uint32_t region_id = 0;
    std::uint16_t category_id = 0;
    Faction owner = Faction::none;
    std::uint32_t owned_since_battle = 0;
    std::uint32_t grace_until_battle = 0;
    std::int64_t debuff_milli = 0;
    std::uint32_t debuff_until_battle = 0;
};

// The new state of a Brecha after battle `battle_id` (R20-R22). Used by the
// resolution job (DB) and by the world thread (memory): one rule, two copies.
void apply_outcome(BrechaState& state, const BrechaOutcome& outcome, std::uint32_t battle_id);

std::vector<BrechaState> load_brecha_states(db::Database& db);
void save_brecha_state(db::Database& db, const BrechaState& state);

void write_snapshot(db::Database& db, const BattleInput& input);
std::optional<BattleInput> load_snapshot(db::Database& db, std::uint32_t battle_id);

void write_output(db::Database& db, std::uint32_t battle_id, const BattleOutput& output);
std::optional<BattleOutput> load_output(db::Database& db, std::uint32_t battle_id);

// Seconds `guid` spent in the world between `from` and `to` (closed intervals in breach_presence).
std::int64_t stored_online_seconds(db::Database& db, std::uint64_t guid, std::int64_t from, std::int64_t to);

}  // namespace tf::breaches
