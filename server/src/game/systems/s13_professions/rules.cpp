#include "game/systems/s13_professions/rules.hpp"

#include <algorithm>

namespace tf::s13 {

Difficulty difficulty(std::uint16_t skill, std::uint16_t yellow, std::uint16_t green, std::uint16_t grey) {
    if (skill < yellow) return Difficulty::orange;
    if (skill < green) return Difficulty::yellow;
    if (skill < grey) return Difficulty::green;
    return Difficulty::gray;
}

double skill_up_chance(std::uint16_t skill, std::uint16_t yellow, std::uint16_t green, std::uint16_t grey) {
    switch (difficulty(skill, yellow, green, grey)) {
        case Difficulty::orange: return 1.0;
        case Difficulty::gray: return 0.0;
        default: return static_cast<double>(grey - skill) / static_cast<double>(grey - yellow);
    }
}

std::uint32_t craft_success_pct(std::uint32_t base_pct, std::uint16_t skill, std::uint16_t required, std::int32_t bonus_pts) {
    const std::int64_t value = static_cast<std::int64_t>(base_pct) + (static_cast<std::int64_t>(skill) - required) + bonus_pts;
    return static_cast<std::uint32_t>(std::clamp<std::int64_t>(value, 0, 98));
}

std::uint64_t Rng::next() {
    std::uint64_t z = (state_ += 0x9E3779B97F4A7C15ull);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return z ^ (z >> 31);
}

double Rng::unit() { return static_cast<double>(next() >> 11) * (1.0 / 9007199254740992.0); }

std::uint32_t Rng::between(std::uint32_t min, std::uint32_t max) {
    if (max <= min) return min;
    return min + static_cast<std::uint32_t>(next() % (static_cast<std::uint64_t>(max - min) + 1));
}

std::uint64_t mix_seed(std::uint64_t a, std::uint64_t b) {
    Rng rng(a ^ (b * 0xD6E8FEB86659FD93ull));
    return rng.next();
}

}  // namespace tf::s13
