#include "game/systems/s21_movement/movement_rule.hpp"

#include <array>
#include <cmath>

namespace tf::movement {

namespace {

// The same constants as the client (0.70710678, not sqrt(0.5) computed here),
// so both sides round the same way.
constexpr float kDiagonal = 0.70710678f;
constexpr std::array<Vec2, kMaxDirection + 1> kDirections = {{
    {0.0f, 0.0f},             // 0 still
    {0.0f, -1.0f},            // 1 N
    {kDiagonal, -kDiagonal},  // 2 NE
    {1.0f, 0.0f},             // 3 E
    {kDiagonal, kDiagonal},   // 4 SE
    {0.0f, 1.0f},             // 5 S
    {-kDiagonal, kDiagonal},  // 6 SW
    {-1.0f, 0.0f},            // 7 W
    {-kDiagonal, -kDiagonal}, // 8 NW
}};

// Facing values on the wire (SMSG_LOGIN_VERIFY_WORLD, SMSG_OBJECT_CREATE...).
constexpr std::uint8_t kFacingDown = 0;
constexpr std::uint8_t kFacingLeft = 1;
constexpr std::uint8_t kFacingRight = 2;
constexpr std::uint8_t kFacingUp = 3;

}  // namespace

Vec2 direction_vector(std::uint8_t direction) {
    return direction <= kMaxDirection ? kDirections[direction] : Vec2{};
}

bool is_free(Vec2 position, const WalkableFn& walkable) {
    const std::array<Vec2, 4> corners = {{
        {position.x - kFeetHalfWidth, position.y - kFeetHalfHeight},
        {position.x + kFeetHalfWidth, position.y - kFeetHalfHeight},
        {position.x - kFeetHalfWidth, position.y + kFeetHalfHeight},
        {position.x + kFeetHalfWidth, position.y + kFeetHalfHeight},
    }};
    for (const auto& corner : corners) {
        if (!walkable(static_cast<int>(std::floor(corner.x)), static_cast<int>(std::floor(corner.y)))) return false;
    }
    return true;
}

Vec2 step(Vec2 position, std::uint8_t direction, float speed, const WalkableFn& walkable, float dt) {
    if (direction == 0 || direction > kMaxDirection) return position;
    const Vec2 unit = kDirections[direction];
    const Vec2 delta{unit.x * speed * dt, unit.y * speed * dt};

    Vec2 result = position;
    const Vec2 try_x{result.x + delta.x, result.y};
    if (is_free(try_x, walkable)) result = try_x;
    const Vec2 try_y{result.x, result.y + delta.y};
    if (is_free(try_y, walkable)) result = try_y;
    return result;
}

float tick_speed(float base_speed, std::uint8_t flags, bool swimming) {
    if (swimming) return base_speed * kSwimFactor;
    return (flags & kRunFlag) != 0 ? base_speed * kRunFactor : base_speed;
}

std::uint8_t facing_for(std::uint8_t direction, std::uint8_t current) {
    switch (direction) {
        case 1: return kFacingUp;
        case 5: return kFacingDown;
        case 2: case 3: case 4: return kFacingRight;
        case 6: case 7: case 8: return kFacingLeft;
        default: return current;
    }
}

}  // namespace tf::movement
