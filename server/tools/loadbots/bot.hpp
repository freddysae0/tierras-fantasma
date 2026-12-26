// One load bot: a player without graphics (docs/arquitectura/prueba-de-carga.md).
//
// It speaks the real protocol, like the Godot client: ticket from the HTTPS
// authserver, ENet connection, encryption, character list, enter the world.
// Once inside it walks, fights, talks and chooses in the Breaches.
//
// A bot never blocks: step() is called every few milliseconds by its worker
// thread, which owns it. Only the ticket comes from another thread.
#pragma once

#include "common/net/enet_transport.hpp"
#include "common/opcodes.hpp"

#include <array>
#include <chrono>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <random>
#include <string>
#include <unordered_map>
#include <vector>

namespace tf::load {

using Clock = std::chrono::steady_clock;

struct BotSettings {
    bool encrypt = true;     // like World.EncryptPackets of the server
    bool prepare = false;    // only create the account's character, then leave
    bool crowd = false;      // everybody in the same place: stay close and fight players
    float wander_radius = 25.0f;
};

struct Ticket {
    std::string ticket;
    std::string address;
    std::uint16_t port = 0;
};

// What the bots of one worker have measured since the last report.
struct BotStats {
    std::vector<float> ping_ms;      // CMSG_PING -> SMSG_PONG: network + waiting for the tick
    std::vector<float> move_ms;      // CMSG_MOVE_INPUT -> its SMSG_MOVE_ACK
    std::vector<float> enter_ms;     // ENet connection -> in the world
    std::map<std::string, std::uint64_t> counters;

    void count(const std::string& name, std::uint64_t amount = 1) { counters[name] += amount; }
    void merge(const BotStats& other);
};

class Bot {
public:
    enum class Phase { waiting, connecting, encrypting, authenticating, resting, listing, creating, entering, playing, left, failed };

    Bot(std::size_t index, const BotSettings& settings);

    void start(const Ticket& ticket, Clock::time_point now, BotStats& stats);
    void step(Clock::time_point now, BotStats& stats);
    void leave();

    Phase phase() const { return phase_; }
    bool started() const { return phase_ != Phase::waiting; }
    std::size_t index() const { return index_; }
    bool dead() const { return life_ != Life::alive; }
    std::size_t known_entities() const { return seen_.size(); }
    // UDP bytes and datagrams since the connection, also after losing it.
    net::EnetClient::Traffic traffic() const { return link_ ? link_->traffic() : last_traffic_; }

private:
    enum class Life { alive, corpse, ghost };
    struct Seen {
        std::uint8_t type = 0;
        std::uint8_t faction = 0;
        bool ghost = false;
        float x = 0, y = 0;
    };

    void enter_phase(Phase phase, Clock::time_point now);
    void fail(const std::string& why, BotStats& stats);
    void send(Opcode opcode, const std::function<void(ByteBuffer&)>& write = {});
    void handle(Packet& packet, Clock::time_point now, BotStats& stats);
    void handle_character_list(ByteBuffer& b, Clock::time_point now);
    void handle_chunks(ByteBuffer& b);
    void authenticate(Clock::time_point now);
    void create_character();

    void play(Clock::time_point now, BotStats& stats);
    std::uint8_t choose_direction(Clock::time_point now, BotStats& stats);
    std::uint8_t walk_back_to_corpse(Clock::time_point now);
    void look_for_target(Clock::time_point now);
    void move(std::uint8_t direction, Clock::time_point now);
    void talk(BotStats& stats);
    void choose_breach(BotStats& stats);

    int random(int from, int to) { return std::uniform_int_distribution<int>(from, to)(random_); }
    std::chrono::milliseconds between(int from_ms, int to_ms) { return std::chrono::milliseconds(random(from_ms, to_ms)); }

    std::size_t index_;
    BotSettings settings_;
    std::mt19937 random_;
    Phase phase_ = Phase::waiting;
    Clock::time_point phase_since_{};
    Clock::time_point connected_at_{};
    std::unique_ptr<net::EnetClient> link_;
    net::EnetClient::Traffic last_traffic_;
    Ticket ticket_;
    std::size_t name_attempt_ = 0;
    std::uint64_t guid_ = 0;

    // The world as this client knows it.
    std::unordered_map<std::uint64_t, Seen> seen_;
    std::map<std::pair<std::int32_t, std::int32_t>, bool> chunks_;
    float x_ = 0, y_ = 0, home_x_ = 0, home_y_ = 0;
    std::vector<std::uint32_t> spells_;

    // What it is doing.
    Life life_ = Life::alive;
    float corpse_x_ = 0, corpse_y_ = 0;
    Clock::time_point life_action_at_{};
    std::uint64_t target_ = 0;
    Clock::time_point target_until_{}, attack_at_{}, cast_at_{}, look_at_{};
    std::unordered_map<std::uint64_t, Clock::time_point> refused_targets_;
    std::uint8_t direction_ = 0, sent_direction_ = 0;
    Clock::time_point direction_until_{};
    float last_x_ = 0, last_y_ = 0;
    int stuck_ = 0;
    std::uint32_t cast_id_ = 0, messages_ = 0;

    std::uint32_t sequence_ = 0, ping_sequence_ = 0;
    std::array<Clock::time_point, 256> input_sent_{};  // by sequence % 256
    Clock::time_point ping_sent_{};
    Clock::time_point next_input_{}, next_ping_{}, next_talk_{}, next_breach_{};
};

const char* phase_name(Bot::Phase phase);

}  // namespace tf::load
