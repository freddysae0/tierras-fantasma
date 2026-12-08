// Deterministic hashing and value noise (docs/sistemas/22-generacion-del-mundo.md).
//
// Value noise: a random value in [0, 1) at every integer point of the plane
// (taken from a hash of the point and the seed, so nothing is stored), and a
// smooth blend between the 4 points around (x, y). fbm() adds several layers
// ("octaves"), each with double frequency and half amplitude: big shapes plus
// small detail. Only integer hashing, + and *: the same seed gives the same
// world on every run.
#pragma once

#include <cmath>
#include <cstdint>

namespace tf::worldgen {

// 32-bit integer hash of a lattice point (a "lowbias32"-style finalizer).
inline std::uint32_t hash32(std::uint32_t seed, std::int32_t x, std::int32_t y) {
    std::uint32_t h = seed ^ (static_cast<std::uint32_t>(x) * 0x27D4EB2Du) ^ (static_cast<std::uint32_t>(y) * 0x165667B1u);
    h ^= h >> 16;
    h *= 0x7FEB352Du;
    h ^= h >> 15;
    h *= 0x846CA68Bu;
    h ^= h >> 16;
    return h;
}

// Mixes a 64-bit value into 32 bits (seeds of each noise layer).
inline std::uint32_t mix_seed(std::uint64_t seed, std::uint32_t salt) {
    std::uint64_t z = seed + 0x9E3779B97F4A7C15ull * (salt + 1);
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ull;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBull;
    return static_cast<std::uint32_t>((z ^ (z >> 31)) >> 32);
}

// A hash as a float in [0, 1).
inline float unit(std::uint32_t h) { return static_cast<float>(h >> 8) * (1.0f / 16777216.0f); }

inline float value_noise(std::uint32_t seed, float x, float y) {
    const float fx = std::floor(x);
    const float fy = std::floor(y);
    const auto ix = static_cast<std::int32_t>(fx);
    const auto iy = static_cast<std::int32_t>(fy);
    const float tx = x - fx;
    const float ty = y - fy;
    // Smoothstep: no visible creases at the lattice lines.
    const float sx = tx * tx * (3.0f - 2.0f * tx);
    const float sy = ty * ty * (3.0f - 2.0f * ty);
    const float a = unit(hash32(seed, ix, iy));
    const float b = unit(hash32(seed, ix + 1, iy));
    const float c = unit(hash32(seed, ix, iy + 1));
    const float d = unit(hash32(seed, ix + 1, iy + 1));
    const float top = a + (b - a) * sx;
    const float bottom = c + (d - c) * sx;
    return top + (bottom - top) * sy;
}

// Fractal sum of `octaves` layers, normalised to [0, 1).
inline float fbm(std::uint32_t seed, float x, float y, int octaves) {
    float sum = 0.0f;
    float amplitude = 0.5f;
    float total = 0.0f;
    for (int i = 0; i < octaves; ++i) {
        // Each octave gets its own seed and an offset, so layers do not align.
        sum += amplitude * value_noise(seed + static_cast<std::uint32_t>(i) * 0x9E3779B9u, x, y);
        total += amplitude;
        x = x * 2.0f + 17.13f;
        y = y * 2.0f + 5.71f;
        amplitude *= 0.5f;
    }
    return sum / total;
}

}  // namespace tf::worldgen
