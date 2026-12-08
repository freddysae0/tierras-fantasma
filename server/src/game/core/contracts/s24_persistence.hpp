// Contract of system 24 (docs/sistemas/24-persistencia.md). The owner system implements it and
// provides it in install(); others get it from world.services().get<IPersistence>().
// Adding a method is fine (implement it in the owner, fake it in tests);
// changing or removing one breaks other systems: avoid it.
//
// Persistent guids are not here but in World::guids() (game/core/guid_generator.hpp),
// because systems declare their guid columns in install(), before this service exists.
#pragma once

#include "game/core/entity.hpp"

#include <cstdint>

namespace tf {

class IPersistence {
public:
    virtual ~IPersistence() = default;
    // Saves the player on the next tick (like AzerothCore's additional saves).
    // Several requests in the same tick give one save.
    virtual void request_save(const Player& player) = 0;
    // Unix time when a character deleted at `deleted_at` is purged for good
    // (CharDelete.KeepDays). 02 shows it in the character list.
    virtual std::int64_t purge_at(std::int64_t deleted_at) const = 0;
    // Starts a hot backup of auth and characters now (GM command, tf_dbtool is the offline one).
    virtual void backup_now() = 0;
};

}  // namespace tf
