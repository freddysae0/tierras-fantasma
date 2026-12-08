#include "game/systems/s09_items/guid_allocator.hpp"

#include <algorithm>

namespace tf::s09 {

GuidBlock reserve_guid_block(db::Database& db, std::string_view kind, std::uint64_t size) {
    db::Transaction tx(db);
    db.prepare("INSERT OR IGNORE INTO guid_allocator (kind, next_free) VALUES (?1, 1)").bind(1, kind).run();

    auto next = db.prepare("SELECT next_free FROM guid_allocator WHERE kind = ?1");
    next.bind(1, kind);
    next.step();
    std::uint64_t first = static_cast<std::uint64_t>(next.column_int(0));

    auto highest = db.prepare("SELECT COALESCE(MAX(guid), 0) FROM item_instance");
    highest.step();
    first = std::max(first, static_cast<std::uint64_t>(highest.column_int(0)) + 1);

    db.prepare("UPDATE guid_allocator SET next_free = ?1 WHERE kind = ?2")
        .bind(1, static_cast<std::int64_t>(first + size))
        .bind(2, kind)
        .run();
    tx.commit();
    return {first, first + size};
}

void GuidPool::add_block(GuidBlock block) {
    requested_ = false;
    if (current_.remaining() == 0) current_ = block;
    else pending_ = block;
}

std::uint64_t GuidPool::take() {
    if (current_.remaining() == 0 && pending_) {
        current_ = *pending_;
        pending_.reset();
    }
    if (current_.remaining() == 0) return 0;
    return current_.first++;
}

}  // namespace tf::s09
