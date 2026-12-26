// Entering and leaving the world (docs/sistemas/02-personajes.md, R28-R49):
//
//   CMSG_PLAYER_LOGIN -> check ownership -> world.characters().load(guid)
//     -> Player added -> session in_world -> SMSG_LOGIN_VERIFY_WORLD
//     -> PlayerEnteredWorld (21 then sends SMSG_OBJECT_CREATE of what is near)
//   CMSG_LOGOUT_REQUEST -> instant in a rest area, 20 s countdown elsewhere
//     -> PlayerLeavingWorld -> save -> Player removed -> SMSG_LOGOUT_COMPLETE
//   SessionClosed with a character in the world -> same, without packets; in
//     combat, 20 s later (R42). A login meanwhile gets that same body (R43).
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s17_zones.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/core/contracts/s25_dungeons.hpp"
#include "game/systems/s02_characters/characters.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <memory>

namespace tf::characters {

namespace {

constexpr std::uint8_t kLastStarterLevel = 10;  // R32b: up to here you go back to the settlement of your race
constexpr int kSearchRadius = 16;  // tiles around an unwalkable saved position (R32)

std::uint64_t first_save_offset(ObjectGuid guid, std::uint64_t interval_ms) {
    // Spread the first save inside the interval so not everybody saves at once
    // (R47). Deterministic per guid: tests stay reproducible.
    const auto offset = (guid.counter() * 2654435761ull) % interval_ms;
    return offset == 0 ? interval_ms : offset;
}

}  // namespace

// --------------------------------------------------- CMSG_PLAYER_LOGIN ---

void Characters::handle_player_login(Session& session, Packet& packet) {
    const auto raw_guid = packet.payload.read_u64();
    if (!raw_guid || packet.payload.remaining() != 0) {
        close_session(session, SessionCloseReason::PROTOCOL_ERROR);
        return;
    }
    auto& screen = sessions_[session.id()];
    // Already in the world, or another login is loading: drop it (R28).
    if (session.state() != tf::SessionState::authenticated || screen.login_pending) {
        metrics().increment("character_login_total.duplicate");
        return;
    }
    const ObjectGuid guid{*raw_guid};
    if (guid.type() != GuidType::player) {
        fail_login(session, CharLoginFailure::LOGIN_NO_CHARACTER);
        return;
    }
    const auto token = next_login_token_++;
    screen.login_pending = true;
    screen.login_token = token;
    screen.login_started_ms = world_.now_ms();

    struct Check {
        bool found = false;
        std::uint32_t account_id = 0;
        int state = 0;
        std::uint32_t at_login = 0;
    };
    auto check = std::make_shared<Check>();
    world_.characters_db().post(
        [guid, check](db::Database& db) {
            auto s = db.prepare("SELECT account_id, state, at_login FROM characters WHERE guid = ?1");
            s.bind(1, static_cast<std::int64_t>(guid.counter()));
            if (!s.step()) return;
            check->found = true;
            check->account_id = static_cast<std::uint32_t>(s.column_int(0));
            check->state = static_cast<int>(s.column_int(1));
            check->at_login = static_cast<std::uint32_t>(s.column_int(2));
        },
        [this, session_id = session.id(), guid, token, check] {
            Session* target = world_.find_session(session_id);
            auto it = sessions_.find(session_id);
            if (!target || it == sessions_.end() || it->second.login_token != token) return;
            if (!check->found || check->state != 1) return fail_login(*target, CharLoginFailure::LOGIN_NO_CHARACTER);
            if (check->account_id != target->account_id()) {  // R29
                it->second.login_pending = false;
                return foreign_guid(*target, Opcode::CMSG_PLAYER_LOGIN);
            }
            if (check->at_login & kAtLoginRename) return fail_login(*target, CharLoginFailure::LOGIN_RENAME_REQUIRED);

            // One character in the world per account: the old one is saved and
            // removed, its session closed, and this load starts once the save
            // is written (no duplication through two sessions).
            Player* old = nullptr;
            world_.for_each_player([&](Player& p) {
                if (p.account_id == target->account_id()) old = &p;
            });
            if (old) {
                Session* old_session = world_.find_session(old->session_id);
                if (old_session && old_session != target) close_session(*old_session, SessionCloseReason::DUPLICATE_LOGIN);
                if (stays_in_fight(*old)) {
                    // Another character is no way out of a fight: first this one has to leave.
                    if (old->guid() != guid) return fail_login(*target, CharLoginFailure::LOGIN_ERROR);
                    if (old_session) {
                        old_session->set_player_guid(0);
                        old_session->set_state(tf::SessionState::authenticated);
                    }
                    it->second.login_pending = false;
                    it->second.login_token = 0;
                    online_[guid].cut_ends_ms = 0;
                    enter(*target, *old, false, /*same_body=*/true);
                    metrics().increment("character_login_total.same_body");
                    log::info("character.login", {{"result", "same_body"}, {"account_id", old->account_id}, {"guid", guid.raw}});
                    return;
                }
                leave_world(*old, "kicked", [this, session_id, guid, token] { start_load(session_id, guid, token); });
                return;
            }
            start_load(session_id, guid, token);
        });
}

void Characters::start_load(std::uint64_t session_id, ObjectGuid guid, std::uint64_t token) {
    world_.characters().load(guid, [this, session_id, guid, token](bool ok, std::vector<CharacterPart::Apply> applies) {
        finish_login(session_id, guid, token, ok, std::move(applies));
    });
}

void Characters::finish_login(std::uint64_t session_id, ObjectGuid guid, std::uint64_t token, bool ok,
                              std::vector<CharacterPart::Apply> applies) {
    Session* session = world_.find_session(session_id);
    auto it = sessions_.find(session_id);
    if (!session || it == sessions_.end() || it->second.login_token != token) return;  // gone or timed out
    const auto load_ms = world_.now_ms() - it->second.login_started_ms;
    if (!ok || world_.find_player(guid)) return fail_login(*session, CharLoginFailure::LOGIN_ERROR);
    it->second.login_pending = false;
    it->second.login_token = 0;

    auto player = std::make_unique<Player>(guid);
    for (auto& apply : applies) apply(*player);
    const bool position_fixed = fix_position(*player);
    Player& ref = world_.add_player(std::move(player));
    auto& info = ref.get_or_add<CharacterInfo>();
    info.online = true;
    info.entered_ms = world_.now_ms();
    online_[guid] = OnlineState{0, world_.now_ms() + first_save_offset(guid, settings_.save_interval_ms), 0};

    const bool first_login = (info.at_login & kAtLoginFirstLogin) != 0;
    enter(*session, ref, first_login, /*same_body=*/false);
    if (first_login) {  // R34: the lore intro of the race, once
        info.at_login &= ~kAtLoginFirstLogin;
        ByteBuffer intro;
        intro.write_u8(ref.race_id);
        const StartPosition* start = data_.start(ref.race_id);
        intro.write_u32(start ? start->intro_text_id : 0);
        session->send({Opcode::SMSG_FIRST_LOGIN_INTRO, std::move(intro)});
    }

    // R35: online flag, last login and the last character of the account.
    const auto account = ref.account_id;
    world_.characters_db().post([guid, account](db::Database& db) {
        const auto now = db::unix_now();
        const auto counter = static_cast<std::int64_t>(guid.counter());
        db.prepare("UPDATE characters SET online = 1, last_login_at = ?2 WHERE guid = ?1").bind(1, counter).bind(2, now).run();
        db.prepare("INSERT OR IGNORE INTO account_character_meta (account_id) VALUES (?1)").bind(1, account).run();
        db.prepare("UPDATE account_character_meta SET last_character_guid = ?2 WHERE account_id = ?1")
            .bind(1, account)
            .bind(2, counter)
            .run();
    });

    metrics().increment("character_login_total.ok");
    metrics().increment(ref.faction == Faction::veil ? "characters_online.veil" : "characters_online.seal");
    log::info("character.login", {{"result", "ok"},
                                  {"account_id", account},
                                  {"guid", guid.raw},
                                  {"load_ms", load_ms},
                                  {"first_login", first_login},
                                  {"position_fixed", position_fixed}});
}

void Characters::enter(Session& session, Player& player, bool first_login, bool same_body) {
    player.session_id = session.id();
    session.set_player_guid(player.guid().raw);
    session.set_state(tf::SessionState::in_world);
    ByteBuffer verify;
    verify.write_u16(static_cast<std::uint16_t>(player.position.map_id));
    verify.write_f32(player.position.x);
    verify.write_f32(player.position.y);
    verify.write_u8(static_cast<std::uint8_t>(player.position.facing));  // 0 down, 1 left, 2 right, 3 up
    session.send({Opcode::SMSG_LOGIN_VERIFY_WORLD, std::move(verify)});
    world_.events().publish(PlayerEnteredWorld{player.guid(), first_login, same_body});
}

// R42: without its player, but still in the world.
bool Characters::stays_in_fight(const Player& player) const {
    if (settings_.cut_stay_ms == 0) return false;
    const auto it = online_.find(player.guid());
    if (it != online_.end() && it->second.cut_ends_ms != 0) return true;
    const auto* combat = world_.services().get<ICombat>();
    return combat && combat->in_combat(player);
}

void Characters::fail_login(Session& session, CharLoginFailure reason) {
    if (auto it = sessions_.find(session.id()); it != sessions_.end()) {
        it->second.login_pending = false;
        it->second.login_token = 0;
    }
    ByteBuffer payload;
    payload.write_u8(static_cast<std::uint8_t>(reason));
    session.send({Opcode::SMSG_CHARACTER_LOGIN_FAILED, std::move(payload)});
    metrics().increment("character_login_total.failed_" + std::to_string(static_cast<int>(reason)));
    log::info("character.login", {{"result", static_cast<int>(reason)}, {"account_id", session.account_id()}});
}

// R32: a saved position that is no longer walkable moves to the nearest
// walkable tile within 16 tiles, or to the start position of the race.
bool Characters::fix_position(Player& player) {
    ITerrain* terrain = world_.services().get<ITerrain>();
    auto& p = player.position;
    // The world was made again (90_001_new_world.sql): its old coordinates mean nothing.
    if (auto* info = player.get<CharacterInfo>(); info && (info->at_login & kAtLoginNewWorld) != 0) {
        info->at_login &= ~kAtLoginNewWorld;
        send_home(player, terrain);
        return true;
    }
    // Saved inside a dungeon copy (25) that is no longer there, or no longer
    // theirs: out to its entrance. Never to a map that does not exist.
    bool left_dungeon = false;
    if (is_instance_map(p.map_id)) {
        const auto* dungeons = world_.services().get<IDungeons>();
        if (!dungeons || !dungeons->can_return(player)) {
            const StartPosition* fallback = data_.start(player.race_id);
            const auto home = terrain ? terrain->start_location(player.race_id) : std::nullopt;
            const auto exit = dungeons ? dungeons->exit_for(player) : std::nullopt;
            if (exit) p = *exit;
            else if (home) p = Position{home->map_id, home->x, home->y, Facing::south};
            else p = fallback ? fallback->position : Position{};
            left_dungeon = true;
        }
    }
    if (!terrain || terrain->is_walkable(p.map_id, p.x, p.y)) return left_dungeon;
    for (int radius = 1; radius <= kSearchRadius; ++radius) {
        float best_distance = 1e9f;
        float best_x = 0, best_y = 0;
        for (int dx = -radius; dx <= radius; ++dx) {
            for (int dy = -radius; dy <= radius; ++dy) {
                if (std::max(std::abs(dx), std::abs(dy)) != radius) continue;  // only the ring
                const float x = p.x + static_cast<float>(dx), y = p.y + static_cast<float>(dy);
                const float distance = std::hypot(static_cast<float>(dx), static_cast<float>(dy));
                if (distance < best_distance && terrain->is_walkable(p.map_id, x, y)) {
                    best_distance = distance;
                    best_x = x;
                    best_y = y;
                }
            }
        }
        if (best_distance < 1e9f) {
            p.x = best_x;
            p.y = best_y;
            return true;
        }
    }
    send_home(player, terrain);
    return true;
}

// The square of the capital of its race or, for the youngest, where the race begins.
void Characters::send_home(Player& player, const ITerrain* terrain) {
    std::optional<PointOfInterest> home;
    if (terrain) {
        home = terrain->start_location(player.race_id);
        if (player.level > kLastStarterLevel) {
            for (const auto& city : terrain->points_of_interest(0, PoiKind::capital)) {
                if (city.race_id == player.race_id) home = city;
            }
        }
    }
    if (home) {
        const auto plaza = terrain->mark(home->key, "plaza");
        player.position = plaza.value_or(Position{home->map_id, home->x, home->y, Facing::south});
    } else if (const StartPosition* start = data_.start(player.race_id)) {
        player.position = start->position;
    }
}

// ------------------------------------------------- CMSG_LOGOUT_REQUEST ---

void Characters::handle_logout_request(Session& session, Packet&) {
    Player* player = world_.player_of(session);
    if (!player || is_logging_out(*player)) return;  // repeated requests are ignored

    auto respond = [&session](LogoutResult result, bool instant, std::uint8_t seconds) {
        ByteBuffer payload;
        payload.write_u8(static_cast<std::uint8_t>(result));
        payload.write_u8(instant ? 1 : 0);
        payload.write_u8(seconds);
        session.send({Opcode::SMSG_LOGOUT_RESPONSE, std::move(payload)});
    };
    if (ICombat* combat = world_.services().get<ICombat>(); combat && combat->in_combat(*player)) {  // R36
        respond(LogoutResult::LOGOUT_IN_COMBAT, false, 0);
        return;
    }
    IZones* zones = world_.services().get<IZones>();
    if ((zones && zones->is_rest_area(player->position)) || settings_.logout_seconds == 0) {  // R37
        respond(LogoutResult::LOGOUT_OK, true, 0);
        complete_logout(*player, "instant");
        return;
    }
    respond(LogoutResult::LOGOUT_OK, false, static_cast<std::uint8_t>(settings_.logout_seconds));  // R38
    online_[player->guid()].logout_at_ms = world_.now_ms() + settings_.logout_seconds * 1000ull;
}

void Characters::handle_logout_cancel(Session& session, Packet&) {
    if (Player* player = world_.player_of(session)) cancel_logout(*player, LogoutCancelReason::REQUESTED);
}

void Characters::on_entered_combat(const EnteredCombat& event) {
    if (event.entity.type() != GuidType::player) return;
    if (Player* player = world_.find_player(event.entity)) cancel_logout(*player, LogoutCancelReason::COMBAT);  // R39
}

void Characters::complete_logout(Player& player, const char* kind) {
    const auto session_id = player.session_id;
    leave_world(player, kind);
    if (Session* session = world_.find_session(session_id)) session->send({Opcode::SMSG_LOGOUT_COMPLETE, {}});
}

void Characters::leave_world(Player& player, const char* kind, std::function<void()> after_save) {
    const auto guid = player.guid();
    const auto session_id = player.session_id;
    world_.events().publish(PlayerLeavingWorld{guid});

    std::uint64_t session_s = 0;
    bool resting = false;
    if (IZones* zones = world_.services().get<IZones>()) resting = zones->is_rest_area(player.position);
    if (auto* info = player.get<CharacterInfo>()) {
        info->online = false;
        info->logout_resting = resting;
        session_s = (world_.now_ms() - info->entered_ms) / 1000;
    }
    // save() copies the state now; the write happens on the DB worker. The
    // follow-up waits for it, and always runs on a later tick (after removal).
    world_.characters().save(player, [this, after_save = std::move(after_save)](bool) {
        if (after_save) after_saves_.push_back(after_save);
    });
    online_.erase(guid);
    world_.remove_player(guid);
    if (Session* session = world_.find_session(session_id); session && session->player_guid() == guid.raw) {
        session->set_player_guid(0);
        session->set_state(tf::SessionState::authenticated);
    }
    metrics().increment(std::string("character_logout_total.") + kind);
    log::info("character.logout",
              {{"guid", guid.raw}, {"kind", kind}, {"session_s", session_s}, {"in_rest_area", resting}});
}

void Characters::on_session_closed(const SessionClosed& event) {
    sessions_.erase(event.session_id);
    if (event.player.empty()) return;
    Player* player = world_.find_player(event.player);
    if (!player || player->session_id != event.session_id) return;
    if (!stays_in_fight(*player)) return leave_world(*player, "disconnect");
    // R42: cutting the connection is no way out of a fight.
    online_[event.player].cut_ends_ms = world_.now_ms() + settings_.cut_stay_ms;
    metrics().increment("character_cut_in_combat_total");
    log::info("character.cut_in_combat", {{"guid", event.player.raw}, {"stay_ms", settings_.cut_stay_ms}});
}

// ---------------------------------------------------------- per tick ---

void Characters::update_world_entry() {
    const auto now = world_.now_ms();

    auto ready = std::move(after_saves_);
    after_saves_.clear();
    for (auto& fn : ready) fn();

    // Loads that take too long (R30): the session stays in the selection.
    for (auto& [session_id, screen] : sessions_) {
        if (!screen.login_pending || now - screen.login_started_ms < settings_.login_timeout_ms) continue;
        if (Session* session = world_.find_session(session_id)) fail_login(*session, CharLoginFailure::LOGIN_TIMEOUT);
    }

    std::vector<ObjectGuid> finished, cut;
    for (auto& [guid, state] : online_) {
        if (state.logout_at_ms != 0 && now >= state.logout_at_ms) {
            finished.push_back(guid);
            continue;
        }
        if (state.cut_ends_ms != 0 && now >= state.cut_ends_ms) {
            cut.push_back(guid);
            continue;
        }
        if (now >= state.next_save_ms) {  // R47
            state.next_save_ms = now + settings_.save_interval_ms;
            if (Player* player = world_.find_player(guid)) world_.characters().save(*player);
        }
    }
    for (auto guid : cut) {
        if (Player* player = world_.find_player(guid)) leave_world(*player, "disconnect");
    }
    for (auto guid : finished) {
        if (Player* player = world_.find_player(guid)) complete_logout(*player, "timed");
    }
}

}  // namespace tf::characters
