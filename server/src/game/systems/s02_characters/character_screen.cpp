// The character screen (docs/sistemas/02-personajes.md, R1-R21):
// list, name check, creation, deletion and the purge of deleted characters.
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/systems/s02_characters/characters.hpp"
#include "game/world.hpp"

#include <memory>

namespace tf::characters {

namespace {

constexpr std::size_t kMaxNameBytes = 64;  // 12 letters of up to 2 bytes, plus room for NFD marks
constexpr std::int64_t kSecondsPerDay = 24 * 3600;
constexpr int kStateActive = 1;
constexpr int kStateDeleted = 2;

std::int64_t db_guid(ObjectGuid guid) { return static_cast<std::int64_t>(guid.counter()); }
ObjectGuid player_guid(std::int64_t counter) { return ObjectGuid::make(GuidType::player, static_cast<std::uint64_t>(counter)); }

void send_create_result(Session& session, Opcode opcode, CharCreateResult result, std::uint64_t guid = 0) {
    ByteBuffer payload;
    payload.write_u8(static_cast<std::uint8_t>(result));
    if (opcode == Opcode::SMSG_CHAR_CREATE) payload.write_u64(guid);
    session.send({opcode, std::move(payload)});
}

void send_delete_result(Session& session, CharDeleteResult result, std::int64_t purge_at = 0) {
    ByteBuffer payload;
    payload.write_u8(static_cast<std::uint8_t>(result));
    payload.write_u64(static_cast<std::uint64_t>(purge_at));
    session.send({Opcode::SMSG_CHAR_DELETE, std::move(payload)});
}

void count_name_rejected(CharCreateResult result, const char* source) {
    const char* reason = name_reject_reason(result);
    metrics().increment(std::string("character_name_rejected_total.") + reason);
    log::info("character.name_rejected", {{"reason", reason}, {"source", source}});
}

}  // namespace

// ------------------------------------------------------ CMSG_CHAR_ENUM ---

void Characters::handle_char_enum(Session& session, Packet&) {
    if (session.state() != tf::SessionState::authenticated) return;  // not from inside the world
    auto& screen = sessions_[session.id()];
    const auto now = world_.now_ms();
    if (screen.enum_sent && now - screen.last_enum_ms < settings_.enum_interval_ms) {
        metrics().increment("character_enum.throttled");
        return;
    }
    screen.enum_sent = true;
    screen.last_enum_ms = now;

    struct Entry {
        std::int64_t guid;
        std::string name;
        std::uint8_t race, klass, level;
        std::uint16_t zone;
        std::uint8_t appearance[kAppearanceSlots];
        std::uint32_t at_login;
        std::int64_t purge_at;
    };
    struct Result {
        std::vector<Entry> list;
        std::int64_t last_guid = 0;
    };
    auto result = std::make_shared<Result>();
    const auto account = session.account_id();
    world_.characters_db().post(
        [account, result](db::Database& db) {
            // Active ones, and deleted ones still recoverable (purge_at > 0 in the packet).
            auto s = db.prepare(
                "SELECT guid, name, race_id, class_id, level, zone_id, body_type, skin_tone, head, hair_style,"
                " hair_color, beard, at_login, COALESCE(purge_at, 0) FROM characters"
                " WHERE account_id = ?1 AND (state = 1 OR (state = 2 AND purge_at > ?2))"
                " ORDER BY list_order IS NULL, list_order, created_at, guid");
            s.bind(1, account).bind(2, db::unix_now());
            while (s.step()) {
                Entry e{};
                e.guid = s.column_int(0);
                e.name = s.column_text(1);
                e.race = static_cast<std::uint8_t>(s.column_int(2));
                e.klass = static_cast<std::uint8_t>(s.column_int(3));
                e.level = static_cast<std::uint8_t>(s.column_int(4));
                e.zone = static_cast<std::uint16_t>(s.column_int(5));
                for (int slot = 0; slot < static_cast<int>(kAppearanceSlots); ++slot) {
                    e.appearance[slot] = static_cast<std::uint8_t>(s.column_int(6 + slot));
                }
                e.at_login = static_cast<std::uint32_t>(s.column_int(12));
                e.purge_at = s.column_int(13);
                result->list.push_back(std::move(e));
            }
            auto meta = db.prepare("SELECT last_character_guid FROM account_character_meta WHERE account_id = ?1");
            meta.bind(1, account);
            if (meta.step()) result->last_guid = meta.column_int(0);
        },
        [this, session_id = session.id(), result] {
            Session* target = world_.find_session(session_id);
            if (!target) return;
            ByteBuffer payload;
            const auto count = std::min<std::size_t>(result->list.size(), 255);  // array length is a u8
            payload.write_u8(static_cast<std::uint8_t>(count));
            for (std::size_t i = 0; i < count; ++i) {
                const auto& e = result->list[i];
                payload.write_u64(player_guid(e.guid).raw);
                payload.write_string(e.name);
                payload.write_u8(e.race);
                payload.write_u8(e.klass);
                payload.write_u8(e.level);
                payload.write_u16(e.zone);
                for (auto value : e.appearance) payload.write_u8(value);
                payload.write_u32(e.at_login);
                payload.write_u8(0);  // banned: character bans are not in v0.1
                payload.write_u64(static_cast<std::uint64_t>(e.purge_at));
            }
            payload.write_u64(result->last_guid ? player_guid(result->last_guid).raw : 0);
            target->send({Opcode::SMSG_CHAR_ENUM, std::move(payload)});
        });
}

// ------------------------------------------------ CMSG_CHAR_NAME_CHECK ---

void Characters::handle_name_check(Session& session, Packet& packet) {
    if (session.state() != tf::SessionState::authenticated) return;
    const auto name = packet.payload.read_string(kMaxNameBytes);
    if (!name || packet.payload.remaining() != 0) {
        close_session(session, SessionCloseReason::PROTOCOL_ERROR);
        return;
    }
    // At most one per second and N per hour (R17).
    auto& screen = sessions_[session.id()];
    const auto now = world_.now_ms();
    while (!screen.name_checks.empty() && now - screen.name_checks.front() >= 3'600'000) screen.name_checks.pop_front();
    if ((!screen.name_checks.empty() && now - screen.last_name_check_ms < 1000) ||
        screen.name_checks.size() >= settings_.name_checks_per_hour) {
        send_create_result(session, Opcode::SMSG_CHAR_NAME_CHECK, CharCreateResult::CHAR_CREATE_RATE_LIMITED);
        return;
    }
    screen.last_name_check_ms = now;
    screen.name_checks.push_back(now);

    const auto check = check_name(*name, data_.name_filter());
    if (check.result != CharCreateResult::CHAR_CREATE_SUCCESS) {
        count_name_rejected(check.result, "check");
        send_create_result(session, Opcode::SMSG_CHAR_NAME_CHECK, check.result);
        return;
    }
    auto taken = std::make_shared<bool>(false);
    world_.characters_db().post(
        [key = check.key, taken](db::Database& db) {
            auto s = db.prepare("SELECT 1 FROM characters WHERE name_key = ?1");
            s.bind(1, key);
            *taken = s.step();
        },
        [this, session_id = session.id(), taken] {
            Session* target = world_.find_session(session_id);
            if (!target) return;
            if (*taken) count_name_rejected(CharCreateResult::CHAR_CREATE_NAME_IN_USE, "check");
            send_create_result(*target, Opcode::SMSG_CHAR_NAME_CHECK,
                               *taken ? CharCreateResult::CHAR_CREATE_NAME_IN_USE : CharCreateResult::CHAR_CREATE_SUCCESS);
        });
}

// ---------------------------------------------------- CMSG_CHAR_CREATE ---

void Characters::handle_char_create(Session& session, Packet& packet) {
    if (session.state() != tf::SessionState::authenticated) return;
    auto& in = packet.payload;
    const auto name = in.read_string(kMaxNameBytes);
    const auto race_id = in.read_u8();
    const auto class_id = in.read_u8();
    Appearance appearance;
    std::uint8_t* slots[kAppearanceSlots] = {&appearance.body_type,  &appearance.skin_tone, &appearance.head,
                                             &appearance.hair_style, &appearance.hair_color, &appearance.beard};
    bool complete = name && race_id && class_id;
    for (auto* slot : slots) {
        const auto value = in.read_u8();
        complete = complete && value.has_value();
        if (value) *slot = *value;
    }
    // A truncated packet, or one with extra fields (faction, level...), is invalid (R5).
    if (!complete || in.remaining() != 0) {
        metrics().increment("character_create.malformed");
        close_session(session, SessionCloseReason::PROTOCOL_ERROR);
        return;
    }

    auto reply = [&session](CharCreateResult result) {
        send_create_result(session, Opcode::SMSG_CHAR_CREATE, result);
        log::info("character.create", {{"result", static_cast<int>(result)}, {"account_id", session.account_id()}});
    };
    // R6, in order: race, class, race-class pair, appearance, name. The limits
    // and the uniqueness are checked in the database.
    const RaceData* race = data_.race(*race_id);
    const ClassData* klass = data_.class_data(*class_id);
    if (!race || !klass) return reply(CharCreateResult::CHAR_CREATE_INVALID_RACE_CLASS);
    if (!race->enabled || !klass->enabled) return reply(CharCreateResult::CHAR_CREATE_DISABLED);
    if (!data_.allowed(*race_id, *class_id)) return reply(CharCreateResult::CHAR_CREATE_INVALID_RACE_CLASS);
    for (std::size_t slot = 0; slot < kAppearanceSlots; ++slot) {
        if (*slots[slot] >= race->options[slot]) return reply(CharCreateResult::CHAR_CREATE_INVALID_APPEARANCE);
    }
    const auto check = check_name(*name, data_.name_filter());
    if (check.result != CharCreateResult::CHAR_CREATE_SUCCESS) {
        count_name_rejected(check.result, "create");
        return reply(check.result);
    }

    struct Result {
        CharCreateResult result = CharCreateResult::CHAR_CREATE_ERROR;
        std::int64_t guid = 0;
    };
    auto result = std::make_shared<Result>();
    StartPosition start = *data_.start(*race_id);
    // The generated world (22) knows where each race starts; the data file is
    // the fallback for tests and for worlds without a generator.
    if (auto* terrain = world_.services().get<ITerrain>()) {
        if (auto poi = terrain->start_location(*race_id)) {
            start.position.map_id = poi->map_id;
            start.position.x = poi->x;
            start.position.y = poi->y;
        }
    }
    const auto account = session.account_id();
    const auto faction = static_cast<int>(race->faction);
    const auto level = static_cast<int>(settings_.start_level);
    const auto per_realm = settings_.per_realm;
    const auto per_hour = settings_.creates_per_hour;
    const auto race_value = static_cast<int>(*race_id);
    const auto class_value = static_cast<int>(*class_id);
    world_.characters_db().post(
        [=, display = check.display, key = check.key](db::Database& db) {
            try {
                db::Transaction tx(db);
                auto count = db.prepare("SELECT COUNT(*) FROM characters WHERE account_id = ?1 AND state = 1");
                count.bind(1, account);
                count.step();
                if (count.column_int(0) >= per_realm) {  // R3
                    result->result = CharCreateResult::CHAR_CREATE_SERVER_LIMIT;
                    return;
                }
                const auto now = db::unix_now();
                std::int64_t window_start = now, in_window = 0;
                auto meta = db.prepare(
                    "SELECT creations_window_start, creations_in_window FROM account_character_meta WHERE account_id = ?1");
                meta.bind(1, account);
                if (meta.step() && now - meta.column_int(0) < 3600) {
                    window_start = meta.column_int(0);
                    in_window = meta.column_int(1);
                }
                if (in_window >= per_hour) {  // R15
                    result->result = CharCreateResult::CHAR_CREATE_RATE_LIMITED;
                    return;
                }
                try {
                    db.prepare(
                          "INSERT INTO characters (account_id, name, name_key, race_id, class_id, gender, level, faction,"
                          " body_type, skin_tone, head, hair_style, hair_color, beard, map_id, position_x, position_y,"
                          " facing, zone_id, at_login, state, created_at)"
                          " VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15, ?16, ?17, ?18, ?19,"
                          " ?20, 1, ?21)")
                        .bind(1, account)
                        .bind(2, display)
                        .bind(3, key)
                        .bind(4, race_value)
                        .bind(5, class_value)
                        .bind(6, static_cast<int>(appearance.body_type))  // gender follows the LPC body type
                        .bind(7, level)
                        .bind(8, faction)
                        .bind(9, static_cast<int>(appearance.body_type))
                        .bind(10, static_cast<int>(appearance.skin_tone))
                        .bind(11, static_cast<int>(appearance.head))
                        .bind(12, static_cast<int>(appearance.hair_style))
                        .bind(13, static_cast<int>(appearance.hair_color))
                        .bind(14, static_cast<int>(appearance.beard))
                        .bind(15, start.position.map_id)
                        .bind(16, static_cast<double>(start.position.x))
                        .bind(17, static_cast<double>(start.position.y))
                        .bind(18, static_cast<int>(start.position.facing))
                        .bind(19, start.zone_id)
                        .bind(20, kAtLoginFirstLogin)
                        .bind(21, now)
                        .run();
                } catch (const db::DbError&) {
                    // The unique index is the referee of a race for a name (R13).
                    result->result = CharCreateResult::CHAR_CREATE_NAME_IN_USE;
                    return;
                }
                result->guid = db.last_insert_id();
                db.prepare("INSERT OR IGNORE INTO account_character_meta (account_id) VALUES (?1)").bind(1, account).run();
                db.prepare(
                      "UPDATE account_character_meta SET creations_window_start = ?2, creations_in_window = ?3"
                      " WHERE account_id = ?1")
                    .bind(1, account)
                    .bind(2, window_start)
                    .bind(3, in_window + 1)
                    .run();
                tx.commit();
                result->result = CharCreateResult::CHAR_CREATE_SUCCESS;
            } catch (const std::exception& e) {
                result->result = CharCreateResult::CHAR_CREATE_ERROR;
                log::error("character.create_failed", {{"account_id", account}, {"error", e.what()}});
            }
        },
        [this, session_id = session.id(), account, result, race_value, class_value, faction] {
            const bool ok = result->result == CharCreateResult::CHAR_CREATE_SUCCESS;
            if (ok) {
                metrics().increment("characters_created_total." + std::to_string(race_value) + "." + std::to_string(class_value));
            } else if (result->result == CharCreateResult::CHAR_CREATE_NAME_IN_USE) {
                count_name_rejected(result->result, "create");
            }
            const auto guid = ok ? player_guid(result->guid).raw : 0;
            log::info("character.create", {{"result", static_cast<int>(result->result)},
                                           {"account_id", account},
                                           {"guid", guid},
                                           {"race", race_value},
                                           {"class", class_value},
                                           {"faction", faction}});
            if (Session* target = world_.find_session(session_id)) {
                send_create_result(*target, Opcode::SMSG_CHAR_CREATE, result->result, guid);
            }
        });
}

// ---------------------------------------------------- CMSG_CHAR_DELETE ---

void Characters::handle_char_delete(Session& session, Packet& packet) {
    if (session.state() != tf::SessionState::authenticated) return;
    const auto raw_guid = packet.payload.read_u64();
    const auto confirmation = packet.payload.read_string(32);
    if (!raw_guid || !confirmation || packet.payload.remaining() != 0) {
        close_session(session, SessionCloseReason::PROTOCOL_ERROR);
        return;
    }
    const ObjectGuid guid{*raw_guid};
    // The confirmation word is exact (R18); a character in the world cannot be deleted.
    if (*confirmation != "BORRAR" || guid.type() != GuidType::player || world_.find_player(guid)) {
        send_delete_result(session, CharDeleteResult::CHAR_DELETE_FAILED);
        return;
    }

    enum class Outcome { failed, foreign, soft, hard };
    struct Result {
        Outcome outcome = Outcome::failed;
        std::int64_t purge_at = 0;
        int level = 0;
    };
    auto result = std::make_shared<Result>();
    const auto account = session.account_id();
    const auto min_level = static_cast<int>(settings_.delete_min_level);
    const auto keep_seconds = settings_.delete_keep_days * kSecondsPerDay;
    world_.characters_db().post(
        [=](db::Database& db) {
            auto s = db.prepare("SELECT account_id, state, level FROM characters WHERE guid = ?1");
            s.bind(1, db_guid(guid));
            if (!s.step()) return;
            if (static_cast<std::uint32_t>(s.column_int(0)) != account) {
                result->outcome = Outcome::foreign;
                return;
            }
            if (s.column_int(1) != kStateActive) return;
            result->level = static_cast<int>(s.column_int(2));
            if (result->level < min_level) {  // R20: levels 1-4 are deleted for good
                result->outcome = Outcome::hard;
                return;
            }
            // R19: recoverable for N days; the name stays taken by this row.
            const auto now = db::unix_now();
            result->purge_at = now + keep_seconds;
            db.prepare("UPDATE characters SET state = ?2, deleted_at = ?3, purge_at = ?4 WHERE guid = ?1")
                .bind(1, db_guid(guid))
                .bind(2, kStateDeleted)
                .bind(3, now)
                .bind(4, result->purge_at)
                .run();
            result->outcome = Outcome::soft;
        },
        [this, session_id = session.id(), account, guid, result] {
            Session* target = world_.find_session(session_id);
            auto finish = [this, session_id, account, guid, result](bool ok, const char* mode) {
                if (ok) metrics().increment(std::string("character_deleted_total.") + mode);
                log::info("character.delete", {{"result", ok ? "ok" : "failed"},
                                               {"account_id", account},
                                               {"guid", guid.raw},
                                               {"character_level", result->level},
                                               {"mode", mode}});
                if (Session* s = world_.find_session(session_id)) {
                    send_delete_result(*s, ok ? CharDeleteResult::CHAR_DELETE_SUCCESS : CharDeleteResult::CHAR_DELETE_FAILED,
                                       ok ? result->purge_at : 0);
                }
            };
            switch (result->outcome) {
                case Outcome::failed: return finish(false, "none");
                case Outcome::foreign:
                    if (target) foreign_guid(*target, Opcode::CMSG_CHAR_DELETE);
                    return;
                case Outcome::soft: return finish(true, "soft");
                case Outcome::hard:
                    // Every system's rows go, in one transaction (CharacterPart::erase).
                    world_.characters().erase(guid, [finish](bool ok) { finish(ok, "hard"); });
                    return;
            }
        });
}

// ------------------------------------------------------------- purge ---

// R21: deleted characters past their recovery deadline are erased for good,
// with every system's rows, one transaction per character.
void Characters::purge_expired() {
    auto expired = std::make_shared<std::vector<std::int64_t>>();
    world_.characters_db().post(
        [expired](db::Database& db) {
            auto s = db.prepare("SELECT guid FROM characters WHERE state = 2 AND purge_at <= ?1");
            s.bind(1, db::unix_now());
            while (s.step()) expired->push_back(s.column_int(0));
        },
        [this, expired] {
            for (auto counter : *expired) {
                const auto guid = player_guid(counter);
                world_.characters().erase(guid, [guid](bool ok) {
                    log::info("character.purge", {{"guid", guid.raw}, {"result", ok ? "ok" : "failed"}});
                });
            }
        });
}

}  // namespace tf::characters
