// Season leaderboards (docs/sistemas/20-progresion-extra.md, R15-R21).
//
// Every hour (configurable) a batch runs on the DB workers, never on the tick:
//   1. auth DB:        accounts left out (GM levels and active bans, R18)
//   2. characters DB:  closes the seasons that ended (final standings and
//                      rewards, once: R19) and ranks the current season into
//                      leaderboard_snapshot (the "photo", R17)
//   3. world thread:   the photo replaces the one in memory; reward titles
//                      reach the characters online
// CMSG_LEADERBOARD_QUERY only reads the photo in memory: queries can never
// make the server compute.
#pragma once

#include "common/session.hpp"
#include "game/systems/s20_progression/progression.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <memory>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <vector>

namespace tf::s20 {

struct BoardRow {
    std::uint32_t rank = 0;
    std::uint64_t guid = 0;  // characters.guid
    std::string name;
    std::uint8_t faction = 0;
    std::uint8_t race_id = 0;
    std::uint8_t class_id = 0;
    std::uint32_t value = 0;
    bool hidden = false;  // chose to hide: only they see their rank
};

struct BoardPhoto {
    std::vector<BoardRow> visible;                      // by rank
    std::unordered_map<std::uint64_t, BoardRow> by_guid;  // visible and hidden
};

// Ranks one board of one season straight from the tables (DB worker only).
// faction 0 = general. Hidden characters keep the rank they would have
// (1 + visible characters ahead) without pushing anyone down.
std::vector<BoardRow> rank_board(db::Database& db, std::uint32_t season_id, LeaderboardBoard board, std::uint8_t faction,
                                 const std::unordered_set<std::uint32_t>& excluded_accounts);

class Leaderboards {
public:
    Leaderboards(World& world, std::shared_ptr<Progression> progression);

    // Startup: the last photo and the seasons already closed.
    void load(db::Database& db);
    // Runs the batch every leaderboard_interval_s.
    void update(std::chrono::milliseconds elapsed);
    // Starts a batch now (also at startup and from tests).
    void run_batch();

    void handle_query(Session& session, Packet& packet);

    const BoardPhoto* photo(LeaderboardBoard board, std::uint8_t faction) const;
    std::uint32_t photo_season() const { return photo_season_; }
    std::int64_t computed_at() const { return computed_at_; }
    bool season_closed(std::uint32_t season_id) const { return closed_.contains(season_id); }

private:
    struct Granted {
        std::uint64_t guid;
        std::uint32_t title_id;
        std::uint32_t item_template;
        std::uint32_t season_id;
    };
    struct BatchResult {
        std::uint32_t season_id = 0;
        std::int64_t computed_at = 0;
        std::array<BoardPhoto, kBoardCount * 3> photos;
        std::vector<std::uint32_t> closed;
        std::vector<Granted> granted;
        bool ok = true;
    };

    static std::size_t slot(LeaderboardBoard board, std::uint8_t faction) {
        return static_cast<std::size_t>(board) * 3 + faction;
    }
    void apply(BatchResult& result);

    World& world_;
    std::shared_ptr<Progression> progression_;
    std::array<BoardPhoto, kBoardCount * 3> photos_;
    std::uint32_t photo_season_ = 0;
    std::int64_t computed_at_ = 0;
    std::unordered_set<std::uint32_t> closed_;
    std::chrono::milliseconds since_last_{0};
    bool running_ = false;
};

}  // namespace tf::s20
