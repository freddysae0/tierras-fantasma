// Pure rules of system 13 (docs/sistemas/13-profesiones-y-fabricacion.md):
// recipe/node colours, skill-up chance, craft success chance and a seeded
// random generator, so any craft or gather can be replayed from its seed.
#pragma once

#include <cstdint>

namespace tf::s13 {

// Same values as ItemCrafted/ResourceGathered::difficulty_color (04 reads them).
enum class Difficulty : std::uint8_t { gray = 0, green = 1, yellow = 2, orange = 3 };

// R9: orange below yellow, yellow below green, green below grey, grey otherwise.
Difficulty difficulty(std::uint16_t skill, std::uint16_t yellow, std::uint16_t green, std::uint16_t grey);

// R10: chance (0..1) of +1 skill after a successful action. Orange 1, grey 0,
// yellow and green (grey - skill) / (grey - yellow).
double skill_up_chance(std::uint16_t skill, std::uint16_t yellow, std::uint16_t green, std::uint16_t grey);

// Decisions: min(98, base + 1 point per skill above the requirement + bonus), never below 0.
std::uint32_t craft_success_pct(std::uint32_t base_pct, std::uint16_t skill, std::uint16_t required, std::int32_t bonus_pts);

// Materials lost when a craft fails: half of each, rounded up (R17).
constexpr std::uint32_t fail_loss(std::uint32_t count) { return (count + 1) / 2; }

// splitmix64: tiny, fast and good enough for game rolls. The same seed always
// gives the same sequence.
class Rng {
public:
    explicit Rng(std::uint64_t seed) : state_(seed) {}
    std::uint64_t next();
    double unit();  // [0, 1)
    std::uint32_t between(std::uint32_t min, std::uint32_t max);  // inclusive
    bool chance_pct(double pct) { return unit() * 100.0 < pct; }

private:
    std::uint64_t state_;
};

// Mixes several values into one seed (base seed, character, counter...).
std::uint64_t mix_seed(std::uint64_t a, std::uint64_t b);

}  // namespace tf::s13
