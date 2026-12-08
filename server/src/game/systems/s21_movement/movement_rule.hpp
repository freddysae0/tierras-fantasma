// The movement rule (docs/sistemas/21-movimiento-y-visibilidad.md, R1-R4).
//
// Written twice on purpose: here (the server decides) and in GDScript
// (client/world/movement.gd, Movement.step: the client predicts). Both run the
// cases in shared/protocol/movement_cases.json, so they cannot drift apart.
//
// One step = one 50 ms tick: move in one of 8 directions at a fixed speed
// (diagonals normalised), the x axis first and then the y axis, each on its
// own, so a character slides along a wall instead of stopping dead. A position
// is free if the 4 corners of the feet box stand on walkable tiles.
#pragma once

#include <cstdint>
#include <functional>

namespace tf::movement {

constexpr float kTickSeconds = 0.05f;
constexpr float kFeetHalfWidth = 0.3f;
constexpr float kFeetHalfHeight = 0.15f;
constexpr std::uint8_t kMaxDirection = 8;  // 0 still; 1-8 = N, NE, E, SE, S, SW, W, NW

struct Vec2 {
    float x = 0.0f;
    float y = 0.0f;
};

// Answers "is the tile (tile_x, tile_y) walkable?".
using WalkableFn = std::function<bool(int tile_x, int tile_y)>;

// Unit vector of a direction (y grows down). Invalid directions give (0, 0).
Vec2 direction_vector(std::uint8_t direction);

// True if the feet box centred on `position` stands on walkable tiles only.
bool is_free(Vec2 position, const WalkableFn& walkable);

// Movement v2 (run and swim). Bit 0 of CMSG_MOVE_INPUT.flags = run.
constexpr std::uint8_t kRunFlag = 1;
constexpr float kRunFactor = 1.6f;   // running on land
constexpr float kSwimFactor = 0.5f;  // in swimmable water: slower, and no running

// Speed for this tick. `swimming` is whether the tile under the centre of the
// position at the start of the tick is water (its 4 corners swimmable).
float tick_speed(float base_speed, std::uint8_t flags, bool swimming);

// The position after one tick.
Vec2 step(Vec2 position, std::uint8_t direction, float speed, const WalkableFn& walkable, float dt = kTickSeconds);

// Facing on the wire (0 down, 1 left, 2 right, 3 up) that best shows a
// direction with the 4 LPC animation rows; still (0) keeps `current`.
std::uint8_t facing_for(std::uint8_t direction, std::uint8_t current);

}  // namespace tf::movement
