// System 21 · Movement and visibility (docs/sistemas/21-movimiento-y-visibilidad.md).
//
// Every tick:
//   1. the sessions queue the CMSG_MOVE_INPUT they received (handle_move_input);
//   2. update() applies ONE input per player with the shared movement rule and
//      answers SMSG_MOVE_ACK;
//   3. GridVisibility sends SMSG_MOVE_UPDATE for what moved and, every few
//      ticks, recalculates who sees what (SMSG_OBJECT_CREATE / DESTROY).
#include "common/config.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s07_death.hpp"
#include "game/core/contracts/s19_moderation.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s21_movement/grid_visibility.hpp"
#include "game/systems/s21_movement/move_inputs.hpp"
#include "game/systems/s21_movement/movement_rule.hpp"
#include "game/world.hpp"

#include <cstdlib>
#include <memory>

namespace tf {

namespace {

float config_float(const Config& config, const std::string& key, float fallback) {
    const std::string text = config.get_string(key, "");
    if (text.empty()) return fallback;
    char* end = nullptr;
    const float value = std::strtof(text.c_str(), &end);
    return end != text.c_str() && value > 0.0f ? value : fallback;
}

std::uint32_t config_count(const Config& config, const std::string& key, std::uint32_t fallback) {
    const auto value = config.get_int(key, fallback);
    return value > 0 ? static_cast<std::uint32_t>(value) : fallback;
}

struct InputLimits {
    std::uint32_t max_per_second = 30;  // Movement.MaxInputsPerSecond (the client sends ~20)
    std::uint32_t max_queued = 10;    // Movement.MaxQueuedInputs
    std::uint32_t idle_ticks = 5;     // Movement.IdleTicks
};

class MovementSystem final : public System {
public:
    std::string_view name() const override { return "s21_movement"; }

    bool install(World& world) override {
        const Config& config = world.config();
        movement::VisibilitySettings settings;
        settings.radius = config_float(config, "Visibility.Radius", settings.radius);
        settings.leave_margin = config_float(config, "Visibility.LeaveMargin", settings.leave_margin);
        settings.cell_size = config_float(config, "Visibility.CellSize", settings.cell_size);
        settings.update_interval = std::chrono::milliseconds(
            config_count(config, "Visibility.UpdateIntervalMs", static_cast<std::uint32_t>(settings.update_interval.count())));
        settings.player_speed = config_float(config, "Movement.PlayerSpeed", settings.player_speed);
        settings.creature_speed = config_float(config, "Movement.CreatureSpeed", settings.creature_speed);
        limits_.max_per_second = config_count(config, "Movement.MaxInputsPerSecond", limits_.max_per_second);
        limits_.max_queued = config_count(config, "Movement.MaxQueuedInputs", limits_.max_queued);
        limits_.idle_ticks = config_count(config, "Movement.IdleTicks", limits_.idle_ticks);

        // Replaces the core's naive IVisibility: the last provide() wins.
        visibility_ = std::make_shared<movement::GridVisibility>(world, settings);
        world.services().provide<IVisibility>(visibility_);
        world.services().provide<IMovement>(visibility_);

        world.opcodes().add(Opcode::CMSG_MOVE_INPUT, SessionState::in_world,
                            [this, &world](Session& session, Packet& packet) { handle_move_input(world, session, packet); });

        auto visibility = visibility_;
        world.events().subscribe<PlayerEnteredWorld>([visibility, &world](const PlayerEnteredWorld& e) {
            Player* player = world.find_player(e.player);
            if (!player) return;
            player->remove<movement::MoveInputs>();  // a body that stayed (02, R43): the new client counts from 1
            visibility->enter_world(*player);
        });
        world.events().subscribe<PlayerLeavingWorld>([visibility](const PlayerLeavingWorld& e) { visibility->untrack(e.player); });
        world.events().subscribe<SessionClosed>([visibility, &world](const SessionClosed& e) {
            // Unless its body stays in a fight (02, R42).
            if (!e.player.empty() && !world.find_player(e.player)) visibility->untrack(e.player);
        });
        world.events().subscribe<EntitySpawned>([visibility, &world](const EntitySpawned& e) {
            if (Entity* entity = world.find_entity(e.entity)) visibility->track(*entity);
        });
        world.events().subscribe<EntityDespawned>([visibility](const EntityDespawned& e) { visibility->untrack(e.entity); });
        return true;
    }

    void update(World& world, std::chrono::milliseconds elapsed) override {
        world.for_each_player([&](Player& player) { apply_next_input(world, player); });
        visibility_->end_tick(elapsed);
    }

private:
    // CMSG_MOVE_INPUT: only queued here; applied in update(), one per tick.
    void handle_move_input(World& world, Session& session, Packet& packet) {
        Player* player = world.player_of(session);
        const auto sequence = packet.payload.read_u32();
        const auto direction = packet.payload.read_u8();
        // flags came with movement v2; older clients do not send it (they walk).
        const std::uint8_t flags = packet.payload.remaining() > 0 ? packet.payload.read_u8().value_or(0) : 0;
        if (!player || !sequence || !direction || *direction > movement::kMaxDirection) {
            metrics().increment("movement.inputs_rejected");
            return;
        }
        // A corpse (07: dead and not released yet) does not move; the ánima does.
        if (const auto* death = world.services().get<IDeath>();
            death && death->death_state(*player) == IDeath::State::corpse) {
            metrics().increment("movement.inputs_dead");
            return;
        }
        // A player frozen by a GM (19) does not move.
        if (const auto* moderation = world.services().get<IModeration>(); moderation && moderation->is_frozen(*player)) {
            metrics().increment("movement.inputs_frozen");
            return;
        }
        auto& inputs = player->get_or_add<movement::MoveInputs>();
        if (*sequence <= inputs.last_received) {
            metrics().increment("movement.inputs_out_of_order");
            return;
        }
        // A speed hack still gains nothing: only one input is applied per tick.
        const auto now = world.now_ms();
        if (now - inputs.window_start_ms >= 1000) {
            inputs.window_start_ms = now;
            inputs.accepted_in_window = 0;
        }
        if (inputs.accepted_in_window >= limits_.max_per_second) {
            metrics().increment("movement.inputs_rate_limited");
            return;
        }
        ++inputs.accepted_in_window;
        inputs.last_received = *sequence;
        inputs.queue.push_back({*sequence, *direction, flags});
        if (inputs.queue.size() > limits_.max_queued) {
            inputs.queue.pop_front();  // keep latency bounded: the oldest goes
            metrics().increment("movement.queue_overflow");
        }
    }

    void apply_next_input(World& world, Player& player) {
        auto* inputs = player.get<movement::MoveInputs>();
        if (!inputs) return;

        if (inputs->queue.empty()) {
            // No input: stand still (never repeat the last direction). After a
            // few ticks the others see it stop, in case the stop was lost.
            if (++inputs->idle_ticks >= limits_.idle_ticks && visibility_->is_moving(player)) {
                visibility_->move_by_input(player, player.position, false);
            }
            // Pushed while it stands still: nothing else would tell its client.
            // The last one is reliable, or a lost packet would leave it elsewhere.
            using Carried = movement::MoveInputs::Carried;
            if (inputs->carried != Carried::no) {
                const bool last = inputs->carried == Carried::before;
                world.send_to(player, movement::make_move_ack(inputs->last_applied, player.position, visibility_->speed(player),
                                                              last ? kReliableChannel : kUnreliableChannel));
                inputs->carried = last ? Carried::no : Carried::before;
            }
            return;
        }
        inputs->idle_ticks = 0;
        const movement::MoveInput input = inputs->queue.front();
        inputs->queue.pop_front();
        inputs->last_applied = input.sequence;
        inputs->carried = movement::MoveInputs::Carried::no;  // its answer says where it is

        const ITerrain* terrain = world.services().get<ITerrain>();
        const auto map_id = player.position.map_id;
        const movement::WalkableFn walkable = [terrain, map_id](int tile_x, int tile_y) {
            // ITerrain answers for the tile that contains (x, y): ask for its centre.
            return !terrain || terrain->is_walkable(map_id, static_cast<float>(tile_x) + 0.5f, static_cast<float>(tile_y) + 0.5f);
        };
        // Movement v2: slower in water (tile under the centre at the start of
        // the tick), faster when running on land. Same rule as the client.
        const bool swimming = terrain && terrain->is_swim_tile(map_id, player.position.x, player.position.y);
        const float speed = movement::tick_speed(visibility_->speed(player), input.flags, swimming);
        const auto next = movement::step({player.position.x, player.position.y}, input.direction, speed, walkable);

        Position to = player.position;
        to.x = next.x;
        to.y = next.y;
        to.facing = facing_from_wire(movement::facing_for(input.direction, facing_to_wire(player.position.facing)));
        visibility_->move_by_input(player, to, input.direction != 0);
        world.send_to(player, movement::make_move_ack(input.sequence, player.position, speed, kUnreliableChannel));
        metrics().increment("movement.inputs_applied");
    }

    InputLimits limits_;
    std::shared_ptr<movement::GridVisibility> visibility_;
};

}  // namespace

namespace systems {
std::unique_ptr<System> make_s21_movement() { return std::make_unique<MovementSystem>(); }
}  // namespace systems

}  // namespace tf
