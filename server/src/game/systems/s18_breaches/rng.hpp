// Reproducible randomness for the battles (18, decision 5).
//
// rng_version 1:
//   - seeds are mixed with SplitMix64 (Steele, Lea and Flood, 2014);
//   - numbers come from a PCG32 generator (O'Neill, 2014: XSH RR output,
//     64-bit LCG state).
// Both are a handful of lines, written here from their published
// descriptions, so a battle replays bit for bit on any machine and compiler.
// Changing anything in this file means bumping kRngVersion.
#pragma once

#include <cstdint>

namespace tf::breaches {

constexpr std::uint16_t kRngVersion = 1;

constexpr std::uint64_t splitmix64(std::uint64_t x) {
    x += 0x9E3779B97F4A7C15ull;
    x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ull;
    x = (x ^ (x >> 27)) * 0x94D049BB133111EBull;
    return x ^ (x >> 31);
}

// H(a, b, c): the seed of one Brecha in one battle.
constexpr std::uint64_t mix_seed(std::uint64_t a, std::uint64_t b, std::uint64_t c) {
    return splitmix64(splitmix64(splitmix64(a) ^ b) ^ c);
}

class Pcg32 {
public:
    explicit Pcg32(std::uint64_t seed) {
        next();
        state_ += seed;
        next();
    }

    std::uint32_t next() {
        const std::uint64_t old = state_;
        state_ = old * 6364136223846793005ull + kIncrement;
        const auto xorshifted = static_cast<std::uint32_t>(((old >> 18u) ^ old) >> 27u);
        const auto rot = static_cast<std::uint32_t>(old >> 59u);
        return (xorshifted >> rot) | (xorshifted << ((32u - rot) & 31u));
    }

    // Uniform in [0, bound) without modulo bias (bound > 0).
    std::uint32_t below(std::uint32_t bound) {
        const std::uint32_t threshold = (0u - bound) % bound;
        for (;;) {
            const std::uint32_t r = next();
            if (r >= threshold) return r % bound;
        }
    }

    // Uniform in [low, high].
    std::int32_t range(std::int32_t low, std::int32_t high) {
        return low + static_cast<std::int32_t>(below(static_cast<std::uint32_t>(high - low + 1)));
    }

private:
    static constexpr std::uint64_t kIncrement = 1442695040888963407ull;  // any odd constant
    std::uint64_t state_ = 0;
};

}  // namespace tf::breaches
