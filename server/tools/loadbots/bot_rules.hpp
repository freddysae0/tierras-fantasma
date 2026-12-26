// Pure rules of the load bots (docs/arquitectura/prueba-de-carga.md): names,
// steering and percentiles. No network here, so tests/test_loadbots.cpp can
// check them.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace tf::load {

// CMSG_MOVE_INPUT directions: 0 = stand still, 1-8 = N, NE, E, SE, S, SW, W, NW (y grows down).
inline std::uint8_t direction_to(float dx, float dy) {
    if (std::abs(dx) < 0.01f && std::abs(dy) < 0.01f) return 0;
    const double turns = std::atan2(static_cast<double>(dx), static_cast<double>(-dy)) / (2.0 * 3.14159265358979323846);
    const int eighth = static_cast<int>(std::lround(turns * 8.0));  // -4..4, 0 = north
    return static_cast<std::uint8_t>((eighth + 8) % 8 + 1);
}

// Account name of bot `index`: "carga0001".
inline std::string account_name(std::size_t index) {
    std::string digits = std::to_string(index);
    if (digits.size() < 4) digits.insert(0, 4 - digits.size(), '0');
    return "carga" + digits;
}

// Character name of bot `index`: only letters and never the same one twice
// (docs/sistemas/02-personajes.md). `attempt` adds a syllable, for when the name
// filter of the server refuses the first one.
inline std::string character_name(std::size_t index, std::size_t attempt = 0) {
    static constexpr const char* kSyllables[] = {"la", "le", "li", "lo", "na", "ne", "ni", "no",
                                                 "ra", "re", "ri", "ro", "sa", "se", "si", "so"};
    std::string name;
    std::size_t rest = index;
    for (int i = 0; i < 3; ++i) {
        name += kSyllables[rest % 16];
        rest /= 16;
    }
    if (attempt > 0) name += kSyllables[(attempt - 1) % 16];
    name[0] = static_cast<char>(name[0] - 'a' + 'A');
    return name;
}

// Nearest-rank percentile (p from 0 to 100). 0 without samples. Sorts `samples`.
inline double percentile(std::vector<float>& samples, double p) {
    if (samples.empty()) return 0.0;
    std::sort(samples.begin(), samples.end());
    const auto rank = static_cast<std::size_t>(std::ceil(p / 100.0 * static_cast<double>(samples.size())));
    return static_cast<double>(samples[std::min(samples.size() - 1, rank == 0 ? 0 : rank - 1)]);
}

}  // namespace tf::load
