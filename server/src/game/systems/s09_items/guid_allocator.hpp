// Item guids reserved by blocks (docs/sistemas/09-objetos.md, R3-R4).
//
// Like ObjectMgr::SetHighestGuids of the WoW emulators (seed from MAX(guid) at
// startup), plus a reservation in guid_allocator committed *before* any guid of
// the block is handed out: after a crash the unused guids of the block are
// lost, never repeated.
#pragma once

#include "common/db/database.hpp"

#include <cstdint>
#include <optional>
#include <string_view>

namespace tf::s09 {

struct GuidBlock {
    std::uint64_t first = 0;  // first free guid of the block
    std::uint64_t end = 0;    // one past the last
    std::uint64_t remaining() const { return end - first; }
};

// Reserves `size` guids of `kind` in one committed transaction. The block
// starts at max(guid_allocator.next_free, MAX(item_instance.guid) + 1).
GuidBlock reserve_guid_block(db::Database& db, std::string_view kind, std::uint64_t size);

// Hands out guids from the current block and keeps the next one ready.
class GuidPool {
public:
    explicit GuidPool(std::uint64_t block_size) : block_size_(block_size) {}

    void add_block(GuidBlock block);
    // 0 if both blocks are used up (the next reservation has not arrived).
    std::uint64_t take();
    // True when it is time to ask for the next block (half of the current used).
    bool wants_block() const { return !pending_ && !requested_ && current_.remaining() <= block_size_ / 2; }
    void mark_requested() { requested_ = true; }
    std::uint64_t block_size() const { return block_size_; }

private:
    std::uint64_t block_size_;
    GuidBlock current_;
    std::optional<GuidBlock> pending_;
    bool requested_ = false;
};

}  // namespace tf::s09
