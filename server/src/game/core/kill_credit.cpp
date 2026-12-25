#include "game/core/kill_credit.hpp"

#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s07_death.hpp"
#include "game/core/contracts/s15_social.hpp"
#include "game/world.hpp"

#include <cmath>

namespace tf {

std::vector<ObjectGuid> kill_owners(World& world, const CreatureKilled& event) {
    const auto first = event.tapped_by.empty() ? event.killer : event.tapped_by;
    if (first.empty()) return {};
    const auto* social = world.services().get<ISocial>();
    auto group = event.tapped_group;
    if (const Player* player = world.find_player(first); player && social && group == 0) group = social->group_id(*player);
    if (group == 0) return {first};
    auto members = social ? social->group_members(group) : std::vector<ObjectGuid>{};
    return members.empty() ? event.tapped_members : members;
}

std::vector<Player*> kill_sharers(World& world, const CreatureKilled& event, float max_tiles) {
    const auto owners = kill_owners(world, event);
    const auto* stats = world.services().get<IUnitStats>();
    const auto* death = world.services().get<IDeath>();
    const Creature* corpse = world.find_creature(event.creature);
    // Without a corpse, where whoever claimed it is (or who killed it).
    const Entity* place = corpse;
    if (!place) place = world.find_entity(event.tapped_by);
    if (!place) place = world.find_entity(event.killer);
    if (!place) return {};
    const Position where = place->position;
    std::vector<Player*> out;
    for (const auto guid : owners) {
        Player* member = world.find_player(guid);
        if (!member || member->position.map_id != where.map_id) continue;
        if ((stats && !stats->is_alive(*member)) || (death && death->is_dead(*member))) continue;
        if (std::hypot(member->position.x - where.x, member->position.y - where.y) <= max_tiles) out.push_back(member);
    }
    return out;
}

}  // namespace tf
