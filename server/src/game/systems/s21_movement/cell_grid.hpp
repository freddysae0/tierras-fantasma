// The grid of cells used to answer "who is near here?" without looking at
// every entity of the world (docs/sistemas/21, R12). Like the cells inside the
// grids of the WoW emulators: a cell is a square of cell_size x cell_size
// tiles of one map and holds the guids of the entities standing in it.
#pragma once

#include "game/core/entity.hpp"

#include <cstdint>
#include <functional>
#include <unordered_map>
#include <vector>

namespace tf::movement {

struct CellKey {
    std::uint32_t map_id = 0;
    std::int32_t cx = 0;
    std::int32_t cy = 0;
    bool operator==(const CellKey&) const = default;
};

struct CellKeyHash {
    std::size_t operator()(const CellKey& key) const {
        std::uint64_t h = key.map_id;
        h = h * 0x9E3779B97F4A7C15ull ^ static_cast<std::uint32_t>(key.cx);
        h = h * 0x9E3779B97F4A7C15ull ^ static_cast<std::uint32_t>(key.cy);
        return static_cast<std::size_t>(h);
    }
};

class CellGrid {
public:
    explicit CellGrid(float cell_size) : cell_size_(cell_size) {}

    float cell_size() const { return cell_size_; }
    CellKey key_of(const Position& position) const;

    void insert(ObjectGuid guid, const CellKey& key);
    void remove(ObjectGuid guid, const CellKey& key);

    // Calls fn for every guid in the cells that the square of side 2 * radius
    // centred on `position` touches. The caller filters by real distance.
    void for_each_near(const Position& position, float radius, const std::function<void(ObjectGuid)>& fn) const;

private:
    float cell_size_;
    std::unordered_map<CellKey, std::vector<ObjectGuid>, CellKeyHash> cells_;
};

}  // namespace tf::movement
