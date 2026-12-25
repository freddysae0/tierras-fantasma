#include "game/core/kill_credit.hpp"

#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s07_death.hpp"
#include "game/core/contracts/s15_social.hpp"
#include "game/world.hpp"

#include <cmath>

namespace tf {

std::vector<Player*> kill_sharers(World& world, const CreatureKilled& event, float max_tiles) {
    Player* tapper = world.find_player(event.tapped_by.empty() ? event.killer : event.tapped_by);
    if (!tapper) return {};
    const auto* social = world.services().get<ISocial>();
    const auto group = social ? social->group_id(*tapper) : 0;
    if (group == 0) return {tapper};

    const auto* stats = world.services().get<IUnitStats>();
    const auto* death = world.services().get<IDeath>();
    const Creature* corpse = world.find_creature(event.creature);
    const Position where = corpse ? corpse->position : tapper->position;
    std::vector<Player*> out;
    for (const auto guid : social->group_members(group)) {
        Player* member = world.find_player(guid);
        if (!member || member->position.map_id != where.map_id) continue;
        if ((stats && !stats->is_alive(*member)) || (death && death->is_dead(*member))) continue;
        if (std::hypot(member->position.x - where.x, member->position.y - where.y) <= max_tiles) out.push_back(member);
    }
    return out;
}

}  // namespace tf
