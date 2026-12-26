#include "tools/loadbots/bot.hpp"

#include "common/crypto.hpp"
#include "common/net/packet_cipher.hpp"
#include "tools/loadbots/bot_rules.hpp"

#include <cmath>
#include <utility>

namespace tf::load {

using namespace std::chrono_literals;

namespace {

constexpr auto kPhaseTimeout = 20s;
constexpr auto kInputPeriod = 50ms;  // the client sends one input per server tick

// Race and class of each bot. Half of them are of each faction.
constexpr std::array<std::pair<std::uint8_t, std::uint8_t>, 4> kCharacters{{{1, 1}, {5, 6}, {1, 2}, {5, 1}}};

float ms_between(Clock::time_point from, Clock::time_point to) { return std::chrono::duration<float, std::milli>(to - from).count(); }

const char* close_reason(std::uint8_t reason) {
    switch (static_cast<SessionCloseReason>(reason)) {
        case SessionCloseReason::DUPLICATE_LOGIN: return "duplicate_login";
        case SessionCloseReason::KICKED: return "kicked";
        case SessionCloseReason::SERVER_SHUTDOWN: return "server_shutdown";
        case SessionCloseReason::IDLE: return "idle";
        case SessionCloseReason::PROTOCOL_ERROR: return "protocol_error";
        default: return "other";
    }
}

}  // namespace

void BotStats::merge(const BotStats& other) {
    ping_ms.insert(ping_ms.end(), other.ping_ms.begin(), other.ping_ms.end());
    move_ms.insert(move_ms.end(), other.move_ms.begin(), other.move_ms.end());
    enter_ms.insert(enter_ms.end(), other.enter_ms.begin(), other.enter_ms.end());
    for (const auto& [name, value] : other.counters) counters[name] += value;
}

const char* phase_name(Bot::Phase phase) {
    switch (phase) {
        case Bot::Phase::waiting: return "waiting";
        case Bot::Phase::connecting: return "connecting";
        case Bot::Phase::encrypting: return "encrypting";
        case Bot::Phase::authenticating: return "authenticating";
        case Bot::Phase::resting: return "resting";
        case Bot::Phase::listing: return "listing";
        case Bot::Phase::creating: return "creating";
        case Bot::Phase::entering: return "entering";
        case Bot::Phase::playing: return "playing";
        case Bot::Phase::left: return "left";
        case Bot::Phase::failed: return "failed";
    }
    return "?";
}

Bot::Bot(std::size_t index, const BotSettings& settings)
    : index_(index), settings_(settings), random_(static_cast<std::mt19937::result_type>(index * 7919 + 1347)) {}

// ------------------------------------------------------------ connection ---

void Bot::enter_phase(Phase phase, Clock::time_point now) {
    phase_ = phase;
    phase_since_ = now;
}

void Bot::fail(const std::string& why, BotStats& stats) {
    stats.count("lost." + why);
    phase_ = Phase::failed;
    if (link_) last_traffic_ = link_->traffic();
    link_.reset();
}

void Bot::start(const Ticket& ticket, Clock::time_point now, BotStats& stats) {
    ticket_ = ticket;
    link_ = std::make_unique<net::EnetClient>();
    connected_at_ = now;
    enter_phase(Phase::connecting, now);
    if (!link_->connect(ticket.address, ticket.port)) fail("no_socket", stats);
}

void Bot::leave() {
    if (link_ && phase_ != Phase::failed) {
        link_->disconnect();
        link_->poll(0);
    }
    if (phase_ != Phase::failed) phase_ = Phase::left;
}

void Bot::send(Opcode opcode, const std::function<void(ByteBuffer&)>& write) {
    Packet packet{opcode, {}};
    if (write) write(packet.payload);
    link_->send(packet);
}

void Bot::step(Clock::time_point now, BotStats& stats) {
    if (!link_ || phase_ == Phase::left || phase_ == Phase::failed) return;
    link_->poll(0);

    // handle() may end the connection, so the packets are taken out first.
    std::vector<Packet> packets;
    packets.swap(link_->inbox());
    for (auto& packet : packets) {
        handle(packet, now, stats);
        if (phase_ == Phase::failed || phase_ == Phase::left) return;
    }
    if (link_->disconnected()) return fail(phase_ == Phase::playing ? "connection_dropped" : std::string("before_playing.") + phase_name(phase_), stats);

    switch (phase_) {
        case Phase::connecting:
            if (!link_->connected()) break;
            if (settings_.encrypt) {
                const auto hash = crypto::sha256(ticket_.ticket);
                auto keys = net::derive_session_keys(hash);
                const auto id = net::ticket_id_of(hash);
                const auto proof = net::key_proof(keys, id);
                send(Opcode::CMSG_ENCRYPTION_START, [&](ByteBuffer& b) {
                    b.write_bytes(id);
                    b.write_bytes(proof);
                });
                link_->set_cipher(std::make_unique<net::PacketCipher>(std::move(keys), net::CipherSide::client));
                enter_phase(Phase::encrypting, now);
            } else {
                authenticate(now);
            }
            break;
        case Phase::resting:
            if (now - phase_since_ < 2100ms) return;  // 02 R1: no character list right after authenticating
            send(Opcode::CMSG_CHAR_ENUM);
            enter_phase(Phase::listing, now);
            break;
        case Phase::playing:
            play(now, stats);
            return;
        default:
            break;
    }
    if (now - phase_since_ > kPhaseTimeout) fail(std::string("timeout.") + phase_name(phase_), stats);
}

void Bot::authenticate(Clock::time_point now) {
    const auto raw = crypto::from_hex(ticket_.ticket).value_or(crypto::Bytes{});
    send(Opcode::CMSG_AUTH_SESSION, [&](ByteBuffer& b) {
        b.write_bytes(raw);
        b.write_u32(kProtocolVersion);
    });
    enter_phase(Phase::authenticating, now);
}

void Bot::create_character() {
    const auto [race, char_class] = kCharacters[index_ % kCharacters.size()];
    send(Opcode::CMSG_CHAR_CREATE, [&, race = race, char_class = char_class](ByteBuffer& b) {
        b.write_string(character_name(index_, name_attempt_));
        b.write_u8(race);
        b.write_u8(char_class);
        for (int i = 0; i < 6; ++i) b.write_u8(0);  // appearance
    });
}

void Bot::handle_character_list(ByteBuffer& b, Clock::time_point now) {
    const auto count = b.read_u8().value_or(0);
    if (count > 0) guid_ = b.read_u64().value_or(0);
    if (guid_ == 0) {
        create_character();
        enter_phase(Phase::creating, now);
    } else if (settings_.prepare) {
        leave();
    } else {
        send(Opcode::CMSG_PLAYER_LOGIN, [&](ByteBuffer& out) { out.write_u64(guid_); });
        enter_phase(Phase::entering, now);
    }
}

// ------------------------------------------------------------ what it hears ---

void Bot::handle_chunks(ByteBuffer& b) {
    const auto map = b.read_u16().value_or(0);
    const auto count = b.read_u8().value_or(0);
    std::vector<std::pair<std::int32_t, std::int32_t>> missing;
    for (std::uint8_t i = 0; i < count; ++i) {
        const auto cx = b.read_i32().value_or(0);
        const auto cy = b.read_i32().value_or(0);
        b.read_u32();  // version
        if (chunks_.emplace(std::pair{cx, cy}, true).second) missing.emplace_back(cx, cy);  // like the client's cache
    }
    if (missing.empty()) return;
    send(Opcode::CMSG_CHUNK_REQUEST, [&](ByteBuffer& out) {
        out.write_u16(map);
        out.write_u8(static_cast<std::uint8_t>(missing.size()));
        for (const auto& [cx, cy] : missing) {
            out.write_i32(cx);
            out.write_i32(cy);
        }
    });
}

void Bot::handle(Packet& packet, Clock::time_point now, BotStats& stats) {
    auto& b = packet.payload;
    switch (packet.opcode) {
        case Opcode::SMSG_SESSION_CLOSED:
            return fail(std::string("closed_by_server.") + close_reason(b.read_u8().value_or(255)), stats);
        case Opcode::SMSG_ENCRYPTION_READY:
            return authenticate(now);
        case Opcode::SMSG_AUTH_RESPONSE: {
            const auto result = b.read_u8().value_or(255);
            if (result != 0) return fail("auth_result_" + std::to_string(result), stats);
            return enter_phase(Phase::resting, now);
        }
        case Opcode::SMSG_CHAR_ENUM:
            if (phase_ == Phase::listing) handle_character_list(b, now);
            return;
        case Opcode::SMSG_CHAR_CREATE: {
            const auto result = static_cast<CharCreateResult>(b.read_u8().value_or(255));
            guid_ = b.read_u64().value_or(0);
            if (result == CharCreateResult::CHAR_CREATE_SUCCESS) {
                stats.count("characters_created");
                if (settings_.prepare) return leave();
                return fail("not_prepared", stats);  // a new character has not been placed: run the preparation
            }
            guid_ = 0;
            const bool bad_name = result == CharCreateResult::CHAR_NAME_RESERVED || result == CharCreateResult::CHAR_NAME_PROFANE;
            if (!bad_name || ++name_attempt_ > 5) return fail("create_result_" + std::to_string(static_cast<int>(result)), stats);
            create_character();
            return;
        }
        case Opcode::SMSG_CHARACTER_LOGIN_FAILED:
            return fail("login_failed_" + std::to_string(b.read_u8().value_or(255)), stats);
        case Opcode::SMSG_LOGIN_VERIFY_WORLD:
            b.read_u16();
            x_ = home_x_ = b.read_f32().value_or(0);
            y_ = home_y_ = b.read_f32().value_or(0);
            stats.enter_ms.push_back(ms_between(connected_at_, now));
            next_input_ = now;
            next_ping_ = now + between(0, 1000);
            next_talk_ = now + between(1000, 20000);
            next_breach_ = now + between(1000, 10000);
            look_at_ = now + between(500, 3000);
            return enter_phase(Phase::playing, now);
        case Opcode::SMSG_CHUNK_AVAILABLE:
            return handle_chunks(b);
        case Opcode::SMSG_CHUNK_DATA:
            return stats.count("chunks");
        case Opcode::SMSG_OBJECT_CREATE: {
            const auto guid = b.read_u64().value_or(0);
            Seen entity;
            entity.type = b.read_u8().value_or(0);
            b.read_u32();
            b.read_string();
            b.read_u8();
            entity.faction = b.read_u8().value_or(0);
            for (int i = 0; i < 8; ++i) b.read_u8();  // race, class and appearance
            entity.x = b.read_f32().value_or(0);
            entity.y = b.read_f32().value_or(0);
            b.read_u8();
            b.read_f32();
            entity.ghost = b.read_u8().value_or(0) != 0;
            if (guid != guid_) seen_[guid] = entity;
            return stats.count("objects_created");
        }
        case Opcode::SMSG_OBJECT_DESTROY: {
            const auto guid = b.read_u64().value_or(0);
            seen_.erase(guid);
            if (guid == target_) target_ = 0;
            return;
        }
        case Opcode::SMSG_MOVE_UPDATE: {
            auto it = seen_.find(b.read_u64().value_or(0));
            stats.count("move_updates");
            if (it == seen_.end()) return;
            it->second.x = b.read_f32().value_or(it->second.x);
            it->second.y = b.read_f32().value_or(it->second.y);
            return;
        }
        case Opcode::SMSG_MOVE_ACK: {
            const auto sequence = b.read_u32().value_or(0);
            x_ = b.read_f32().value_or(x_);
            y_ = b.read_f32().value_or(y_);
            auto& sent = input_sent_[sequence % input_sent_.size()];
            if (sequence_ - sequence < input_sent_.size() && sent != Clock::time_point{}) {
                stats.move_ms.push_back(ms_between(sent, now));
                sent = {};
            }
            return;
        }
        case Opcode::SMSG_PONG:
            if (b.read_u32().value_or(0) == ping_sequence_) stats.ping_ms.push_back(ms_between(ping_sent_, now));
            return;
        case Opcode::SMSG_SPELLBOOK: {
            const auto count = b.read_u8().value_or(0);
            spells_.clear();
            for (std::uint8_t i = 0; i < count; ++i) spells_.push_back(b.read_u32().value_or(0));
            return;
        }
        case Opcode::SMSG_PLAYER_DIED:
            life_ = Life::corpse;
            life_action_at_ = now + between(1000, 4000);
            target_ = 0;
            corpse_x_ = x_;
            corpse_y_ = y_;
            return stats.count("deaths");
        case Opcode::SMSG_CORPSE_LOCATION: {
            b.read_u32();
            corpse_x_ = b.read_f32().value_or(corpse_x_);
            corpse_y_ = b.read_f32().value_or(corpse_y_);
            const auto wait = std::chrono::milliseconds(b.read_u32().value_or(0));
            life_ = Life::ghost;
            life_action_at_ = now + wait;
            return;
        }
        case Opcode::SMSG_RESURRECTED:
            life_ = Life::alive;
            return stats.count("resurrections");
        case Opcode::SMSG_UNIT_DIED: {
            const auto guid = b.read_u64().value_or(0);
            if (guid == target_) {
                target_ = 0;
                stats.count("targets_killed");
            }
            refused_targets_[guid] = now + 60s;
            return;
        }
        case Opcode::SMSG_ATTACK_SWING_ERROR: {
            const auto why = static_cast<AttackSwingError>(b.read_u8().value_or(0));
            if (why == AttackSwingError::SWING_NOT_IN_RANGE || target_ == 0) return;
            refused_targets_[target_] = now + 60s;  // it cannot be attacked: look for another one
            target_ = 0;
            return stats.count("attacks_refused");
        }
        case Opcode::SMSG_ATTACK_START:
            if (b.read_u64().value_or(0) == guid_) stats.count("attacks_started");
            return;
        case Opcode::SMSG_SPELL_GO:
            if (b.read_u64().value_or(0) == guid_) stats.count("spells_cast");
            return;
        case Opcode::SMSG_MESSAGECHAT:
            return stats.count("chat_received");
        case Opcode::SMSG_CHAT_RESTRICTED:
            return stats.count("chat_restricted");
        case Opcode::SMSG_BATTLE_CHOICE_RESULT:
            return stats.count("breach_choice_result_" + std::to_string(b.read_u8().value_or(255)));
        case Opcode::SMSG_BATTLE_RESULT:
            return stats.count("breach_battle_results");
        default:
            return;
    }
}

// ------------------------------------------------------------ what it does ---

void Bot::play(Clock::time_point now, BotStats& stats) {
    if (now >= next_ping_) {
        next_ping_ = now + 1s;
        ping_sent_ = now;
        send(Opcode::CMSG_PING, [&](ByteBuffer& b) { b.write_u32(++ping_sequence_); });
    }
    if (now >= next_talk_ && life_ == Life::alive) {
        next_talk_ = now + between(12000, 28000);
        talk(stats);
    }
    if (now >= next_breach_) {
        next_breach_ = now + between(15000, 45000);
        choose_breach(stats);
    }
    if (now < next_input_) return;
    next_input_ += kInputPeriod;
    if (next_input_ + 250ms < now) next_input_ = now + kInputPeriod;  // this machine was late: do not send a burst
    move(choose_direction(now, stats), now);
}

std::uint8_t Bot::choose_direction(Clock::time_point now, BotStats& stats) {
    if (life_ == Life::corpse) {
        if (now >= life_action_at_) {
            life_action_at_ = now + 3s;
            send(Opcode::CMSG_REPOP_REQUEST);
        }
        return 0;
    }
    // Something is in the way: go anywhere else for a while.
    const bool still = std::abs(x_ - last_x_) + std::abs(y_ - last_y_) < 0.02f;
    last_x_ = x_;
    last_y_ = y_;
    stuck_ = still && sent_direction_ != 0 ? stuck_ + 1 : 0;
    if (stuck_ > 10) {
        stuck_ = 0;
        direction_ = static_cast<std::uint8_t>(random(1, 8));
        direction_until_ = now + between(500, 1500);
        return direction_;
    }
    if (life_ == Life::ghost) return now < direction_until_ ? direction_ : walk_back_to_corpse(now);

    if (target_ == 0 && now >= look_at_) {
        look_at_ = now + between(1000, 3000);
        look_for_target(now);
    }
    if (target_ != 0) {
        const auto it = seen_.find(target_);
        if (it == seen_.end() || now >= target_until_) {
            send(Opcode::CMSG_ATTACK_STOP);
            target_ = 0;
        } else {
            const float dx = it->second.x - x_, dy = it->second.y - y_;
            const float distance = std::hypot(dx, dy);
            if (distance < 3.0f && now >= attack_at_) {
                attack_at_ = now + 4s;
                send(Opcode::CMSG_ATTACK_START, [&](ByteBuffer& b) {
                    b.write_u64(target_);
                    b.write_u8(0);  // melee
                });
            }
            if (distance < 15.0f && now >= cast_at_ && !spells_.empty()) {
                cast_at_ = now + between(1500, 3500);
                const auto spell = spells_[static_cast<std::size_t>(random(0, static_cast<int>(spells_.size()) - 1))];
                send(Opcode::CMSG_CAST_SPELL, [&](ByteBuffer& b) {
                    b.write_u32(++cast_id_);
                    b.write_u32(spell);
                    b.write_u64(target_);
                    b.write_f32(it->second.x);
                    b.write_f32(it->second.y);
                });
                stats.count("casts_sent");
            }
            if (now < direction_until_) return direction_;
            return distance > 1.3f ? direction_to(dx, dy) : std::uint8_t{0};
        }
    }

    // Wander, never far from home.
    if (now >= direction_until_) {
        const float dx = home_x_ - x_, dy = home_y_ - y_;
        const bool far_away = std::hypot(dx, dy) > settings_.wander_radius;
        direction_ = far_away ? direction_to(dx, dy) : static_cast<std::uint8_t>(random(0, 8));
        direction_until_ = now + between(400, 2000);
    }
    return direction_;
}

std::uint8_t Bot::walk_back_to_corpse(Clock::time_point now) {
    const float dx = corpse_x_ - x_, dy = corpse_y_ - y_;
    if (std::hypot(dx, dy) > 1.5f) return direction_to(dx, dy);
    if (now >= life_action_at_) {
        life_action_at_ = now + 2s;
        send(Opcode::CMSG_RECLAIM_CORPSE);
    }
    return 0;
}

// The nearest one it may attack: a player of the other faction in a crowd, a creature elsewhere.
void Bot::look_for_target(Clock::time_point now) {
    const std::uint8_t faction = kCharacters[index_ % kCharacters.size()].first <= 4 ? 1 : 2;
    const auto wanted = static_cast<std::uint8_t>(settings_.crowd ? ObjectType::OBJECT_PLAYER : ObjectType::OBJECT_CREATURE);
    float best = settings_.crowd ? 12.0f : 25.0f;
    for (const auto& [guid, entity] : seen_) {
        if (entity.type != wanted || entity.ghost || entity.faction == faction) continue;
        const float distance = std::hypot(entity.x - x_, entity.y - y_);
        if (distance >= best) continue;
        const auto refused = refused_targets_.find(guid);
        if (refused != refused_targets_.end() && now < refused->second) continue;
        best = distance;
        target_ = guid;
    }
    if (target_ == 0) return;
    target_until_ = now + 25s;
    attack_at_ = now;
    cast_at_ = now + between(300, 1500);
    send(Opcode::CMSG_SET_SELECTION, [&](ByteBuffer& b) { b.write_u64(target_); });
}

void Bot::move(std::uint8_t direction, Clock::time_point now) {
    if (direction == 0 && sent_direction_ == 0) return;  // the client sends the stop only once
    sent_direction_ = direction;
    const auto sequence = ++sequence_;
    input_sent_[sequence % input_sent_.size()] = now;
    send(Opcode::CMSG_MOVE_INPUT, [&](ByteBuffer& b) {
        b.write_u32(sequence);
        b.write_u8(direction);
        b.write_u8(target_ != 0 || life_ == Life::ghost ? 1 : 0);  // run
    });
}

void Bot::talk(BotStats& stats) {
    const bool channel = random(0, 4) == 0;  // one out of five goes to General
    const std::string text = "Mensaje de prueba " + std::to_string(++messages_) + " de " + account_name(index_);
    send(Opcode::CMSG_MESSAGECHAT, [&](ByteBuffer& b) {
        b.write_u8(static_cast<std::uint8_t>(channel ? ChatMsgType::CHAT_MSG_CHANNEL : ChatMsgType::CHAT_MSG_SAY));
        b.write_string("");
        b.write_u32(channel ? 1 : 0);
        b.write_string(text);
    });
    stats.count("chat_sent");
}

void Bot::choose_breach(BotStats& stats) {
    // The first Breaches of each faction (server/data/s18_breaches/brechas.json): defend one of its own.
    const bool seal = kCharacters[index_ % kCharacters.size()].first <= 4;
    send(Opcode::CMSG_BATTLE_STATE_QUERY);
    send(Opcode::CMSG_BATTLE_CHOOSE, [&](ByteBuffer& b) {
        b.write_u32(static_cast<std::uint32_t>(seal ? random(1, 3) : random(4, 5)));
        b.write_u8(static_cast<std::uint8_t>(BattleSide::BATTLE_SIDE_DEFENSE));
        b.write_u8(static_cast<std::uint8_t>(BattleDruidMode::BATTLE_MODE_NONE));
        b.write_u8(0);  // no supplies
    });
    stats.count("breach_choices_sent");
}

}  // namespace tf::load
