#include "game/systems/s21_movement/cell_grid.hpp"

#include <algorithm>
#include <cmath>

namespace tf::movement {

CellKey CellGrid::key_of(const Position& position) const {
    return {position.map_id, static_cast<std::int32_t>(std::floor(position.x / cell_size_)),
            static_cast<std::int32_t>(std::floor(position.y / cell_size_))};
}

void CellGrid::insert(ObjectGuid guid, const CellKey& key) { cells_[key].push_back(guid); }

void CellGrid::remove(ObjectGuid guid, const CellKey& key) {
    auto it = cells_.find(key);
    if (it == cells_.end()) return;
    auto& guids = it->second;
    auto found = std::find(guids.begin(), guids.end(), guid);
    if (found != guids.end()) {
        *found = guids.back();  // order inside a cell does not matter
        guids.pop_back();
    }
    if (guids.empty()) cells_.erase(it);
}

void CellGrid::for_each_near(const Position& position, float radius, const std::function<void(ObjectGuid)>& fn) const {
    const auto min_x = static_cast<std::int32_t>(std::floor((position.x - radius) / cell_size_));
    const auto max_x = static_cast<std::int32_t>(std::floor((position.x + radius) / cell_size_));
    const auto min_y = static_cast<std::int32_t>(std::floor((position.y - radius) / cell_size_));
    const auto max_y = static_cast<std::int32_t>(std::floor((position.y + radius) / cell_size_));
    for (auto cy = min_y; cy <= max_y; ++cy) {
        for (auto cx = min_x; cx <= max_x; ++cx) {
            auto it = cells_.find({position.map_id, cx, cy});
            if (it == cells_.end()) continue;
            for (const auto guid : it->second) fn(guid);
        }
    }
}

}  // namespace tf::movement
