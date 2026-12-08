#include "game/systems/s20_progression/leaderboards.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s11_mail.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <string_view>

namespace tf::s20 {

namespace {

constexpr std::uint64_t kQueryIntervalMs = 3000;
constexpr std::uint8_t kMaxPages = 10;
constexpr std::array<LeaderboardBoard, kBoardCount> kBoards = {
    LeaderboardBoard::BOARD_SEASON_HONOR, LeaderboardBoard::BOARD_BATTLES_WON,
    LeaderboardBoard::BOARD_ACHIEVEMENT_POINTS, LeaderboardBoard::BOARD_REGIONS_DISCOVERED};

// R18: GM accounts (in any realm or in this one) and active bans or suspensions.
std::unordered_set<std::uint32_t> load_excluded_accounts(db::Database& auth, std::uint32_t realm_id, std::int64_t now) {
    std::unordered_set<std::uint32_t> out;
    const char* queries[] = {
        "SELECT id FROM account WHERE access_level >= 1",
        "SELECT account_id FROM account_access WHERE access_level >= 1 AND (realm_id = ?1 OR realm_id = -1)",
        "SELECT account_id FROM account_ban WHERE active = 1 AND account_id IS NOT NULL AND (expires_at IS NULL OR expires_at > ?2)",
    };
    for (const char* sql : queries) {
        try {  // 01's tables: tolerate a database without them
            auto q = auth.prepare(sql);
            if (std::string_view(sql).find("?1") != std::string_view::npos) q.bind(1, realm_id);
            if (std::string_view(sql).find("?2") != std::string_view::npos) q.bind(2, now);
            while (q.step()) out.insert(static_cast<std::uint32_t>(q.column_int(0)));
        } catch (const std::exception& e) {
            log::warn("leaderboard.exclusions_unavailable", {{"error", e.what()}});
        }
    }
    return out;
}

void write_board_row(ByteBuffer& b, const BoardRow& row) {
    b.write_u32(row.rank);
    b.write_string(row.name);
    b.write_u8(row.faction);
    b.write_u8(row.race_id);
    b.write_u8(row.class_id);
    b.write_u32(row.value);
}

}  // namespace

std::vector<BoardRow> rank_board(db::Database& db, std::uint32_t season_id, LeaderboardBoard board, std::uint8_t faction,
                                 const std::unordered_set<std::uint32_t>& excluded_accounts) {
    auto q = db.prepare(
        "SELECT s.character_guid, s.value, c.name, c.race_id, c.class_id, c.account_id,"
        "       COALESCE(p.faction_side, 0), COALESCE(p.hide_from_ingame_boards, 0)"
        " FROM character_season_stat s"
        " JOIN characters c ON c.guid = s.character_guid"
        " LEFT JOIN character_privacy p ON p.character_guid = s.character_guid"
        " WHERE s.season_id = ?1 AND s.stat = ?2 AND s.value > 0 AND c.deleted_at IS NULL"
        "   AND (?3 = 0 OR COALESCE(p.faction_side, 0) = ?3)"
        " ORDER BY s.value DESC, s.character_guid ASC");
    q.bind(1, season_id).bind(2, static_cast<int>(board_stat(board))).bind(3, static_cast<int>(faction));
    std::vector<BoardRow> rows;
    std::uint32_t visible = 0;
    while (q.step()) {
        if (excluded_accounts.contains(static_cast<std::uint32_t>(q.column_int(5)))) continue;
        BoardRow row;
        row.guid = static_cast<std::uint64_t>(q.column_int(0));
        row.value = static_cast<std::uint32_t>(q.column_int(1));
        row.name = q.column_text(2);
        row.race_id = static_cast<std::uint8_t>(q.column_int(3));
        row.class_id = static_cast<std::uint8_t>(q.column_int(4));
        row.faction = static_cast<std::uint8_t>(q.column_int(6));
        row.hidden = q.column_int(7) != 0;
        row.rank = visible + 1;  // hidden rows take the rank they would have, without moving the rest
        if (!row.hidden) ++visible;
        rows.push_back(std::move(row));
    }
    return rows;
}

Leaderboards::Leaderboards(World& world, std::shared_ptr<Progression> progression)
    : world_(world), progression_(std::move(progression)) {}

void Leaderboards::load(db::Database& db) {
    auto closed = db.prepare("SELECT season_id FROM season_state");
    while (closed.step()) closed_.insert(static_cast<std::uint32_t>(closed.column_int(0)));

    auto latest = db.prepare("SELECT COALESCE(MAX(season_id), 0), COALESCE(MAX(computed_at), 0) FROM leaderboard_snapshot");
    if (!latest.step() || latest.column_int(0) == 0) return;
    photo_season_ = static_cast<std::uint32_t>(latest.column_int(0));
    computed_at_ = latest.column_int(1);
    auto rows = db.prepare(
        "SELECT l.board, l.faction_side, l.rank, l.character_guid, l.value, l.hidden, c.name, c.race_id, c.class_id,"
        "       COALESCE(p.faction_side, 0)"
        " FROM leaderboard_snapshot l JOIN characters c ON c.guid = l.character_guid"
        " LEFT JOIN character_privacy p ON p.character_guid = l.character_guid"
        " WHERE l.season_id = ?1 ORDER BY l.board, l.faction_side, l.rank");
    rows.bind(1, photo_season_);
    while (rows.step()) {
        const auto board = static_cast<std::size_t>(rows.column_int(0));
        const auto faction = static_cast<std::size_t>(rows.column_int(1));
        if (board >= kBoardCount || faction > 2) continue;
        BoardRow row;
        row.rank = static_cast<std::uint32_t>(rows.column_int(2));
        row.guid = static_cast<std::uint64_t>(rows.column_int(3));
        row.value = static_cast<std::uint32_t>(rows.column_int(4));
        row.hidden = rows.column_int(5) != 0;
        row.name = rows.column_text(6);
        row.race_id = static_cast<std::uint8_t>(rows.column_int(7));
        row.class_id = static_cast<std::uint8_t>(rows.column_int(8));
        row.faction = static_cast<std::uint8_t>(rows.column_int(9));
        auto& photo = photos_[board * 3 + faction];
        if (!row.hidden) photo.visible.push_back(row);
        photo.by_guid[row.guid] = row;
    }
}

void Leaderboards::update(std::chrono::milliseconds elapsed) {
    since_last_ += elapsed;
    const std::chrono::milliseconds interval{static_cast<std::int64_t>(progression_->settings().leaderboard_interval_s) * 1000};
    if (since_last_ < interval) return;
    since_last_ = std::chrono::milliseconds{0};
    run_batch();
}

void Leaderboards::run_batch() {
    if (running_) return;
    running_ = true;
    const std::int64_t now = progression_->clock();
    const std::uint32_t realm_id = world_.settings().realm_id;
    const Catalog& catalog = progression_->catalog();
    const Season* current = catalog.season_at(now);
    const std::uint32_t season_id = current ? current->id : 0;
    std::vector<Season> to_close;
    for (const auto& s : catalog.seasons()) {
        if (s.ends_at <= now && !closed_.contains(s.id)) to_close.push_back(s);
    }

    auto excluded = std::make_shared<std::unordered_set<std::uint32_t>>();
    world_.auth_db().post(
        [excluded, realm_id, now](db::Database& auth) { *excluded = load_excluded_accounts(auth, realm_id, now); },
        [this, excluded, season_id, now, to_close = std::move(to_close)]() mutable {
            auto result = std::make_shared<BatchResult>();
            result->season_id = season_id;
            result->computed_at = now;
            world_.characters_db().post(
                [result, excluded, to_close = std::move(to_close)](db::Database& db) {
                    try {
                        // R19: final standings and rewards of every season that ended, once.
                        for (const auto& season : to_close) {
                            const auto started = std::chrono::steady_clock::now();
                            db::Transaction tx(db);
                            auto state = db.prepare("SELECT 1 FROM season_state WHERE season_id = ?1");
                            state.bind(1, season.id);
                            if (state.step()) {
                                result->closed.push_back(season.id);
                                continue;
                            }
                            std::array<std::vector<BoardRow>, kBoardCount> general;
                            for (LeaderboardBoard board : kBoards) {
                                for (std::uint8_t faction = 0; faction <= 2; ++faction) {
                                    auto rows = rank_board(db, season.id, board, faction, *excluded);
                                    auto insert = db.prepare(
                                        "INSERT OR IGNORE INTO season_final (season_id, board, faction_side, rank, character_guid, value)"
                                        " VALUES (?1, ?2, ?3, ?4, ?5, ?6)");
                                    for (const auto& row : rows) {
                                        if (row.hidden) continue;
                                        insert.reset();
                                        insert.bind(1, season.id).bind(2, static_cast<int>(board)).bind(3, static_cast<int>(faction))
                                            .bind(4, row.rank).bind(5, static_cast<std::int64_t>(row.guid)).bind(6, row.value).run();
                                    }
                                    if (faction == 0) general[static_cast<std::size_t>(board)] = std::move(rows);
                                }
                            }
                            std::size_t delivered = 0;
                            for (std::size_t i = 0; i < season.rewards.size(); ++i) {
                                const auto& reward = season.rewards[i];
                                for (const auto& row : general[static_cast<std::size_t>(reward.board)]) {
                                    if (row.hidden || row.rank < reward.rank_from || row.rank > reward.rank_to) continue;
                                    db.prepare(
                                          "INSERT OR IGNORE INTO season_reward_delivery (season_id, character_guid, reward_index, delivered_at)"
                                          " VALUES (?1, ?2, ?3, ?4)")
                                        .bind(1, season.id).bind(2, static_cast<std::int64_t>(row.guid))
                                        .bind(3, static_cast<int>(i)).bind(4, result->computed_at).run();
                                    if (db.changes() == 0) continue;  // already delivered (R19, test 13)
                                    if (reward.reward_title_id != 0) {
                                        db.prepare(
                                              "INSERT OR IGNORE INTO character_title (character_guid, title_id, earned_at, source_ref)"
                                              " VALUES (?1, ?2, ?3, ?4)")
                                            .bind(1, static_cast<std::int64_t>(row.guid)).bind(2, reward.reward_title_id)
                                            .bind(3, result->computed_at).bind(4, "season:" + std::to_string(season.id)).run();
                                    }
                                    result->granted.push_back({row.guid, reward.reward_title_id, reward.reward_item_template, season.id});
                                    ++delivered;
                                }
                            }
                            db.prepare("INSERT INTO season_state (season_id, closed_at) VALUES (?1, ?2)")
                                .bind(1, season.id).bind(2, result->computed_at).run();
                            tx.commit();
                            result->closed.push_back(season.id);
                            const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count();
                            log::info("season.closed", {{"season_id", season.id}, {"rewards_delivered", delivered}, {"duration_ms", ms}});
                        }

                        // R17: the photo of the season running now.
                        if (result->season_id == 0) return;
                        db::Transaction tx(db);
                        db.prepare("DELETE FROM leaderboard_snapshot WHERE season_id = ?1").bind(1, result->season_id).run();
                        auto insert = db.prepare(
                            "INSERT INTO leaderboard_snapshot (season_id, board, faction_side, rank, character_guid, value, hidden, computed_at)"
                            " VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8)");
                        for (LeaderboardBoard board : kBoards) {
                            for (std::uint8_t faction = 0; faction <= 2; ++faction) {
                                const auto started = std::chrono::steady_clock::now();
                                auto rows = rank_board(db, result->season_id, board, faction, *excluded);
                                auto& photo = result->photos[slot(board, faction)];
                                std::size_t hidden = 0;
                                for (const auto& row : rows) {
                                    insert.reset();
                                    insert.bind(1, result->season_id).bind(2, static_cast<int>(board)).bind(3, static_cast<int>(faction))
                                        .bind(4, row.rank).bind(5, static_cast<std::int64_t>(row.guid)).bind(6, row.value)
                                        .bind(7, row.hidden ? 1 : 0).bind(8, result->computed_at).run();
                                    if (row.hidden) ++hidden;
                                    else photo.visible.push_back(row);
                                    photo.by_guid[row.guid] = row;
                                }
                                const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count();
                                metrics().increment("leaderboard_compute_ms", static_cast<std::uint64_t>(ms));
                                log::info("leaderboard.computed", {{"season_id", result->season_id}, {"board", static_cast<int>(board)},
                                                                   {"faction_side", static_cast<int>(faction)}, {"rows", rows.size()},
                                                                   {"excluded", excluded->size()}, {"hidden", hidden}, {"duration_ms", ms}});
                            }
                        }
                        tx.commit();
                    } catch (const std::exception& e) {
                        result->ok = false;
                        log::error("leaderboard.batch_failed", {{"error", e.what()}});
                    }
                },
                [this, result] { apply(*result); });
        });
}

void Leaderboards::apply(BatchResult& result) {
    running_ = false;
    for (std::uint32_t id : result.closed) closed_.insert(id);
    for (const auto& g : result.granted) {
        const ObjectGuid guid = ObjectGuid::make(GuidType::player, g.guid);
        if (g.title_id != 0) {
            if (Player* player = world_.find_player(guid)) progression_->grant_title(*player, g.title_id, "season:" + std::to_string(g.season_id));
        }
        if (g.item_template != 0) {
            if (auto* mail = world_.services().get<IMail>()) {
                SystemMail letter;
                letter.receiver = guid;
                letter.subject = "mail.season_reward";
                letter.body = "season:" + std::to_string(g.season_id);
                letter.items.push_back({g.item_template, 1});
                letter.correlation_id = g.season_id;
                mail->send_system_mail(letter);
            }
        }
    }
    if (!result.ok) return;
    photos_ = std::move(result.photos);
    photo_season_ = result.season_id;
    computed_at_ = result.computed_at;
}

const BoardPhoto* Leaderboards::photo(LeaderboardBoard board, std::uint8_t faction) const {
    if (static_cast<std::size_t>(board) >= kBoardCount || faction > 2) return nullptr;
    return &photos_[slot(board, faction)];
}

void Leaderboards::handle_query(Session& session, Packet& packet) {
    Player* player = world_.player_of(session);
    const auto board = packet.payload.read_u8();
    const auto faction = packet.payload.read_u8();
    const auto page = packet.payload.read_u8();
    if (!player || !board || !faction || !page) return;

    auto& st = progression_->state(*player);
    LeaderboardResult result = LeaderboardResult::LEADERBOARD_OK;
    const BoardPhoto* board_photo = nullptr;
    if (rate_limited(st, Opcode::CMSG_LEADERBOARD_QUERY, world_.now_ms(), kQueryIntervalMs)) {
        result = LeaderboardResult::LEADERBOARD_RATE_LIMITED;
    } else if (*board >= kBoardCount || *faction > 2) {
        result = LeaderboardResult::LEADERBOARD_UNKNOWN_BOARD;
    } else if (*page >= kMaxPages) {
        result = LeaderboardResult::LEADERBOARD_BAD_PAGE;
    } else if (photo_season_ == 0) {
        result = LeaderboardResult::LEADERBOARD_NO_SEASON;
    } else {
        board_photo = photo(static_cast<LeaderboardBoard>(*board), *faction);
    }

    ByteBuffer b;
    b.write_u8(static_cast<std::uint8_t>(result));
    b.write_u8(*board);
    b.write_u8(*faction);
    b.write_u8(*page);
    b.write_u32(photo_season_);
    b.write_u64(static_cast<std::uint64_t>(computed_at_));
    std::uint32_t own_rank = 0, own_value = 0;
    if (board_photo) {
        if (const auto it = board_photo->by_guid.find(player->guid().counter()); it != board_photo->by_guid.end()) {
            own_rank = it->second.rank;
            own_value = it->second.value;
        }
    }
    b.write_u32(own_rank);
    b.write_u32(own_value);
    if (!board_photo) {
        b.write_u8(0);
    } else {
        const std::size_t size = progression_->settings().page_size;
        const std::size_t first = std::min(board_photo->visible.size(), static_cast<std::size_t>(*page) * size);
        const std::size_t last = std::min(board_photo->visible.size(), first + std::min<std::size_t>(size, 255));
        b.write_u8(static_cast<std::uint8_t>(last - first));
        for (std::size_t i = first; i < last; ++i) write_board_row(b, board_photo->visible[i]);
    }
    world_.send_to(*player, {Opcode::SMSG_LEADERBOARD, std::move(b)});
}

}  // namespace tf::s20
