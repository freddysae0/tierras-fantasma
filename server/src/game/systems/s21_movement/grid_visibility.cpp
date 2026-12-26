#include "game/systems/s21_movement/grid_visibility.hpp"

#include "common/metrics.hpp"
#include "game/core/contracts/s06_spells.hpp"
#include "game/core/contracts/s07_death.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s19_moderation.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s21_movement/move_inputs.hpp"
#include "game/systems/s21_movement/movement_rule.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <cmath>

namespace tf::movement {

namespace {

float centre_distance(const Position& a, const Position& b) { return std::hypot(a.x - b.x, a.y - b.y); }

bool same_place(const Position& a, const Position& b) { return a.map_id == b.map_id && a.x == b.x && a.y == b.y; }

Packet object_destroy(ObjectGuid guid) {
    Packet packet{Opcode::SMSG_OBJECT_DESTROY, {}};
    packet.payload.write_u64(guid.raw);
    return packet;
}

}  // namespace

GridVisibility::GridVisibility(World& world, VisibilitySettings settings)
    : world_(world), settings_(settings), grid_(settings.cell_size) {}

// ------------------------------------------------------------ queries ---

Entity* GridVisibility::resolve(ObjectGuid guid) const {
    if (externals_ > 0 && guid.type() != GuidType::player && guid.type() != GuidType::creature) {
        auto it = tracked_.find(guid);
        if (it != tracked_.end() && it->second.external) return it->second.external;
    }
    if (Entity* entity = world_.find_entity(guid)) return entity;
    auto it = tracked_.find(guid);
    return it == tracked_.end() ? nullptr : it->second.external;
}

std::vector<Player*> GridVisibility::players_near(const Position& position, float radius) {
    std::vector<Player*> out;
    grid_.for_each_near(position, radius, [&](ObjectGuid guid) {  // without looking up the creatures: many ask, often
        if (guid.type() != GuidType::player) return;
        Player* player = world_.find_player(guid);
        if (player && player->position.map_id == position.map_id && centre_distance(player->position, position) <= radius) {
            out.push_back(player);
        }
    });
    return out;
}

std::vector<Entity*> GridVisibility::entities_near(const Position& position, float radius) {
    std::vector<ObjectGuid> candidates;
    grid_.for_each_near(position, radius, [&](ObjectGuid guid) { candidates.push_back(guid); });
    std::vector<Entity*> out;
    for (const auto guid : candidates) {
        Entity* entity = resolve(guid);
        if (entity && entity->position.map_id == position.map_id && centre_distance(entity->position, position) <= radius) {
            out.push_back(entity);
        }
    }
    return out;
}

float GridVisibility::distance(const Entity& a, const Entity& b) const {
    const float d = centre_distance(a.position, b.position) - a.radius - b.radius;
    return d > 0.0f ? d : 0.0f;
}

bool GridVisibility::can_see(const Player& player, ObjectGuid entity) const {
    if (entity == player.guid()) return true;
    auto it = tracked_.find(player.guid());
    return it != tracked_.end() && it->second.known.contains(entity);
}

void GridVisibility::send_to_nearby(const Entity& source, const Packet& packet, bool include_self) {
    auto it = tracked_.find(source.guid());
    if (it != tracked_.end()) {
        for (const auto watcher : it->second.watchers) {
            if (Player* player = world_.find_player(watcher)) world_.send_to(*player, packet);
        }
    } else {
        // Not tracked (spawned without EntitySpawned): everyone in the radius.
        for (Player* player : players_near(source.position, settings_.radius)) {
            if (player->guid() != source.guid()) world_.send_to(*player, packet);
        }
    }
    if (include_self) {
        if (Player* self = world_.find_player(source.guid())) world_.send_to(*self, packet);
    }
}

// ----------------------------------------------------------- movement ---

float GridVisibility::speed(const Entity& entity) const {
    const bool player = entity.guid().type() == GuidType::player;
    const auto* custom = entity.get<MoveSpeed>();
    float base = custom ? custom->tiles_per_second : player ? settings_.player_speed : settings_.creature_speed;
    if (const auto* moderation = player ? world_.services().get<IModeration>() : nullptr) {
        base *= moderation->speed_factor(static_cast<const Player&>(entity));
    }
    const auto* spells = player ? world_.services().get<ISpells>() : nullptr;  // 08 moves the creatures with their own rules
    if (!spells) return base;
    constexpr std::uint32_t held = ISpells::control_stunned | ISpells::control_rooted | ISpells::control_feared | ISpells::control_asleep |
                                   ISpells::control_incapacitated;
    if (spells->control_flags(entity) & held) return 0.0f;
    return base * static_cast<float>(std::max(10, 100 + spells->aura_modifier(entity, ISpells::AuraModifier::speed_pct))) / 100.0f;
}

void GridVisibility::set_speed(Entity& entity, float tiles_per_second) {
    entity.get_or_add<MoveSpeed>().tiles_per_second = tiles_per_second;
}

bool GridVisibility::is_moving(const Entity& entity) const {
    auto it = tracked_.find(entity.guid());
    return it != tracked_.end() && it->second.moving;
}

void GridVisibility::mark_moved(ObjectGuid guid, Tracked& tracked) {
    if (tracked.queued) return;
    tracked.queued = true;
    moved_.push_back(guid);
}

void GridVisibility::set_position(Entity& entity, Tracked& tracked, const Position& to) {
    entity.position = to;
    const CellKey cell = grid_.key_of(to);
    if (cell == tracked.cell) return;
    grid_.remove(entity.guid(), tracked.cell);
    grid_.insert(entity.guid(), cell);
    tracked.cell = cell;
}

void GridVisibility::move_by_input(Player& player, const Position& to, bool moving) {
    const Position from = player.position;
    const bool moved = !same_place(from, to);
    auto it = tracked_.find(player.guid());
    if (it == tracked_.end()) {
        player.position = to;
    } else {
        Tracked& tracked = it->second;
        tracked.dirty = tracked.dirty || moved || from.facing != to.facing;
        tracked.moving = moving;
        tracked.server_driven = false;
        if (tracked.dirty || tracked.moving != tracked.sent_moving) mark_moved(player.guid(), tracked);
        set_position(player, tracked, to);
    }
    if (moved) world_.events().publish(EntityMoved{player.guid(), from, to});
}

// Axis by axis, like movement::step, so it slides along a wall.
void GridVisibility::carry(Player& player, float dx, float dy) {
    const auto* terrain = world_.services().get<ITerrain>();
    const auto map_id = player.position.map_id;
    const WalkableFn walkable = [terrain, map_id](int tile_x, int tile_y) {
        return !terrain || terrain->is_walkable(map_id, static_cast<float>(tile_x) + 0.5f, static_cast<float>(tile_y) + 0.5f);
    };
    const Position from = player.position;
    Position to = from;
    if (is_free({to.x + dx, to.y}, walkable)) to.x += dx;
    if (is_free({to.x, to.y + dy}, walkable)) to.y += dy;
    if (same_place(from, to)) return;
    auto it = tracked_.find(player.guid());
    if (it == tracked_.end()) {
        player.position = to;
    } else {
        it->second.dirty = true;
        mark_moved(player.guid(), it->second);
        set_position(player, it->second, to);
    }
    player.get_or_add<MoveInputs>().carried = MoveInputs::Carried::now;
    metrics().increment("movement.carried");
    world_.events().publish(EntityMoved{player.guid(), from, to, true});
}

void GridVisibility::relocate(Entity& entity, const Position& to) {
    const Position from = entity.position;
    const bool jumped = from.map_id != to.map_id || centre_distance(from, to) > settings_.cell_size;
    auto it = tracked_.find(entity.guid());
    const bool was_tracked = it != tracked_.end();
    if (was_tracked) {
        Tracked& tracked = it->second;
        set_position(entity, tracked, to);
        tracked.dirty = true;
        tracked.moving = true;
        tracked.server_driven = true;
        mark_moved(entity.guid(), tracked);
    } else {
        entity.position = to;
    }
    metrics().increment("movement.relocations");
    world_.events().publish(EntityMoved{entity.guid(), from, to});

    // A player moved by the server (teleport): its queued inputs were meant for
    // the old place. Drop them and tell the client where it is, reliably, with
    // the highest sequence received so it forgets those inputs too.
    Player* player = world_.find_player(entity.guid());
    if (player) {
        auto& inputs = player->get_or_add<MoveInputs>();
        inputs.queue.clear();
        inputs.last_applied = inputs.last_received;
        inputs.carried = MoveInputs::Carried::no;
        world_.send_to(*player, make_move_ack(inputs.last_received, player->position, speed(*player), kReliableChannel));
    }

    if (!was_tracked) {
        if (player) {
            enter_world(*player);
        } else {
            track(entity);
        }
    } else if (jumped) {
        refresh_around(entity);
    }
}

// ----------------------------------------------------------- tracking ---

GridVisibility::Tracked& GridVisibility::start_tracking(Entity& entity, Entity* external) {
    auto [it, inserted] = tracked_.try_emplace(entity.guid());
    if (inserted) {
        it->second.external = external;
        if (external) ++externals_;
        // Each player looks around at its own moment: a crowd that came in
        // together would make one tick out of five very long.
        const auto turn = static_cast<std::int64_t>(entity.guid().counter() % 5);
        it->second.look_in = settings_.update_interval * (5 - turn) / 5;
        it->second.cell = grid_.key_of(entity.position);
        grid_.insert(entity.guid(), it->second.cell);
    }
    return it->second;
}

void GridVisibility::enter_world(Player& player) {
    if (is_tracked(player.guid())) untrack(player.guid());
    start_tracking(player, nullptr);
    // The player's own block first: the client creates its character from it.
    world_.send_to(player, object_create(player));
    metrics().increment("visibility.creates");
    world_.events().publish(EntityShown{player.guid(), player.guid()});
    refresh_around(player);
}

void GridVisibility::track(Entity& entity) {
    if (is_tracked(entity.guid())) return;
    if (Player* player = world_.find_player(entity.guid())) {
        enter_world(*player);
        return;
    }
    start_tracking(entity, nullptr);
    refresh_around(entity);
}

void GridVisibility::add_entity(Entity& entity) {
    if (is_tracked(entity.guid())) return;
    start_tracking(entity, &entity);
    refresh_around(entity);
}

void GridVisibility::remove_entity(ObjectGuid entity) { untrack(entity); }

void GridVisibility::untrack(ObjectGuid guid) {
    auto it = tracked_.find(guid);
    if (it == tracked_.end()) return;
    Tracked gone = std::move(it->second);
    if (gone.external) --externals_;
    tracked_.erase(it);
    grid_.remove(guid, gone.cell);

    for (const auto watcher : gone.watchers) {
        auto watcher_it = tracked_.find(watcher);
        if (watcher_it != tracked_.end()) watcher_it->second.known.erase(guid);
        if (Player* player = world_.find_player(watcher)) {
            world_.send_to(*player, object_destroy(guid));
            metrics().increment("visibility.destroys");
        }
    }
    for (const auto known : gone.known) {
        auto known_it = tracked_.find(known);
        if (known_it != tracked_.end()) known_it->second.watchers.erase(guid);
    }
}

// --------------------------------------------------------- visibility ---

void GridVisibility::create_for(Player& viewer, Tracked& viewer_state, Entity& target) {
    viewer_state.known.insert(target.guid());
    auto it = tracked_.find(target.guid());
    if (it != tracked_.end()) it->second.watchers.insert(viewer.guid());
    world_.send_to(viewer, object_create(target));
    metrics().increment("visibility.creates");
    world_.events().publish(EntityShown{viewer.guid(), target.guid()});
}

void GridVisibility::destroy_for(Player& viewer, Tracked& viewer_state, ObjectGuid target) {
    viewer_state.known.erase(target);
    auto it = tracked_.find(target);
    if (it != tracked_.end()) it->second.watchers.erase(viewer.guid());
    world_.send_to(viewer, object_destroy(target));
    metrics().increment("visibility.destroys");
}

bool GridVisibility::is_ghost(const Entity& entity) const {
    if (entity.guid().type() != GuidType::player) return false;
    const auto* death = world_.services().get<IDeath>();
    return death && death->is_ghost(static_cast<const Player&>(entity));
}

void GridVisibility::evaluate(Player& viewer, Tracked& viewer_state, Entity& target) {
    if (target.guid() == viewer.guid()) return;
    const bool known = viewer_state.known.contains(target.guid());
    const bool same_map = target.position.map_id == viewer.position.map_id;
    const float d = centre_distance(target.position, viewer.position);
    // An invisible GM (19) is out of sight for players who may not see it.
    bool allowed = true;
    if (target.guid().type() == GuidType::player) {
        if (const auto* moderation = world_.services().get<IModeration>()) {
            allowed = moderation->can_see(viewer, static_cast<const Player&>(target));
        }
        // Only a ghost sees another one (07, R6).
        if (const auto* death = world_.services().get<IDeath>();
            death && death->is_hidden_from(static_cast<const Player&>(target), viewer)) {
            allowed = false;
        }
    }
    if (!known && allowed && same_map && d <= settings_.radius) {
        create_for(viewer, viewer_state, target);
    } else if (known && (!allowed || !same_map || d > settings_.radius + settings_.leave_margin)) {
        destroy_for(viewer, viewer_state, target.guid());
    }
}

void GridVisibility::update_player(Player& player) {
    auto it = tracked_.find(player.guid());
    if (it == tracked_.end()) return;
    Tracked& state = it->second;  // stays valid: nothing is erased from tracked_ below

    const std::vector<ObjectGuid> known(state.known.begin(), state.known.end());
    std::vector<ObjectGuid> candidates;  // the ones it does not know yet
    grid_.for_each_near(player.position, settings_.radius, [&](ObjectGuid guid) {
        if (!state.known.contains(guid)) candidates.push_back(guid);
    });
    for (const auto guid : candidates) {
        if (Entity* entity = resolve(guid)) evaluate(player, state, *entity);
    }
    for (const auto guid : known) {
        Entity* entity = resolve(guid);
        if (!entity) {
            destroy_for(player, state, guid);
        } else {
            evaluate(player, state, *entity);
        }
    }
}

void GridVisibility::refresh_around(Entity& entity) {
    auto it = tracked_.find(entity.guid());
    if (it == tracked_.end()) return;
    // Players close enough to start seeing it, plus those who see it now
    // (they may have to stop).
    std::vector<ObjectGuid> viewers(it->second.watchers.begin(), it->second.watchers.end());
    for (Player* player : players_near(entity.position, settings_.radius + settings_.leave_margin)) {
        viewers.push_back(player->guid());
    }
    for (const auto guid : viewers) {
        Player* viewer = world_.find_player(guid);
        auto viewer_it = tracked_.find(guid);
        if (viewer && viewer_it != tracked_.end()) evaluate(*viewer, viewer_it->second, entity);
    }
    if (Player* player = world_.find_player(entity.guid())) update_player(*player);
}

// A system forgot the event. It walks everything, so only when the numbers do
// not match, and now and then just in case (one too many hides one too few).
void GridVisibility::find_lost() {
    metrics().increment("visibility.batches");
    constexpr std::uint32_t kFullCheckEvery = 40;  // batches: 10 s
    const bool match = tracked_.size() == world_.player_count() + world_.creature_count() + externals_;
    if (match && ++batches_ % kFullCheckEvery != 0) return;

    // In World but not here: track them anyway, so nothing stays invisible.
    std::vector<ObjectGuid> missing;
    world_.for_each_player([&](Player& p) { if (!is_tracked(p.guid())) missing.push_back(p.guid()); });
    world_.for_each_creature([&](Creature& c) { if (!is_tracked(c.guid())) missing.push_back(c.guid()); });
    for (const auto guid : missing) {
        if (Entity* entity = world_.find_entity(guid)) track(*entity);
    }
    // Here but not in World any more: destroy them for everyone.
    std::vector<ObjectGuid> stale;
    for (const auto& [guid, tracked] : tracked_) {
        if (!resolve(guid)) stale.push_back(guid);
    }
    for (const auto guid : stale) untrack(guid);
}

// R16: every player, once per interval.
void GridVisibility::look_around(std::chrono::milliseconds elapsed) {
    std::vector<ObjectGuid> due;
    world_.for_each_player([&](Player& player) {
        auto it = tracked_.find(player.guid());
        if (it == tracked_.end()) return;
        auto& left = it->second.look_in;
        left -= elapsed;
        if (left.count() > 0) return;
        left += settings_.update_interval;
        if (left.count() <= 0) left = settings_.update_interval;
        due.push_back(player.guid());
    });
    metrics().increment("visibility.player_updates", due.size());
    for (const auto guid : due) {
        if (Player* player = world_.find_player(guid)) update_player(*player);
    }
}

// ------------------------------------------------------------ the tick ---

void GridVisibility::send_move_updates() {
    std::vector<ObjectGuid> now;
    now.swap(moved_);
    metrics().increment("movement.entities_checked", now.size());
    std::vector<ObjectGuid> again;  // still walking: next tick it may have stopped
    for (const auto guid : now) {
        auto it = tracked_.find(guid);
        if (it == tracked_.end() || !it->second.queued) continue;
        Tracked& tracked = it->second;
        tracked.queued = false;
        // Moved by the server last tick but not this one: it has stopped.
        if (tracked.server_driven && !tracked.dirty && tracked.moving) tracked.moving = false;
        const bool changed = tracked.dirty || tracked.moving != tracked.sent_moving;
        tracked.dirty = false;
        tracked.sent_moving = tracked.moving;
        if (tracked.server_driven && tracked.moving) again.push_back(guid);
        if (!changed || tracked.watchers.empty()) continue;
        const Entity* entity = resolve(guid);
        if (!entity) continue;

        Packet packet{Opcode::SMSG_MOVE_UPDATE, {}};
        packet.payload.write_u64(guid.raw);
        packet.payload.write_f32(entity->position.x);
        packet.payload.write_f32(entity->position.y);
        packet.payload.write_u8(facing_to_wire(entity->position.facing));
        packet.payload.write_u8(tracked.moving ? 1 : 0);
        packet.payload.write_u32(server_tick_);
        packet.channel = kUnreliableChannel;
        for (const auto watcher : tracked.watchers) {
            if (Player* player = world_.find_player(watcher)) world_.send_to(*player, packet);
        }
    }
    for (const auto guid : again) mark_moved(guid, tracked_.at(guid));
}

void GridVisibility::end_tick(std::chrono::milliseconds elapsed) {
    ++server_tick_;
    send_move_updates();
    since_batch_ += elapsed;
    if (since_batch_ >= settings_.update_interval) {
        since_batch_ = std::chrono::milliseconds{0};
        find_lost();
    }
    look_around(elapsed);
}

// ------------------------------------------------------------ packets ---

Packet GridVisibility::object_create(const Entity& entity) const {
    std::uint8_t type = static_cast<std::uint8_t>(ObjectType::OBJECT_GAMEOBJECT);
    std::uint32_t template_id = 0;
    std::string name;
    std::uint8_t level = 0;
    Faction faction = Faction::none;
    std::uint8_t race_id = 0;
    std::uint8_t class_id = 0;
    Appearance appearance;

    if (const auto* display = entity.get<ObjectDisplay>()) {
        type = display->object_type;
        template_id = display->template_id;
        name = display->name;
        level = display->level;
        faction = display->faction;
    } else if (const auto* player = dynamic_cast<const Player*>(&entity)) {
        type = static_cast<std::uint8_t>(ObjectType::OBJECT_PLAYER);
        name = player->name;
        level = player->level;
        faction = player->faction;
        race_id = player->race_id;
        class_id = player->class_id;
        if (const auto* look = player->get<Appearance>()) appearance = *look;
    } else if (const auto* creature = dynamic_cast<const Creature*>(&entity)) {
        type = static_cast<std::uint8_t>(ObjectType::OBJECT_CREATURE);
        template_id = creature->entry;
        level = creature->level;
        faction = creature->faction;
        if (auto* creatures = world_.services().get<ICreatures>()) {
            if (const auto* info = creatures->info(creature->entry)) {
                name = info->name;
                appearance = info->appearance;
                race_id = info->race_id;
                if (info->npc_flags != 0) type = static_cast<std::uint8_t>(ObjectType::OBJECT_NPC);
            }
        }
    }

    Packet packet{Opcode::SMSG_OBJECT_CREATE, {}};
    auto& b = packet.payload;
    b.write_u64(entity.guid().raw);
    b.write_u8(type);
    b.write_u32(template_id);
    b.write_string(name);
    b.write_u8(level);
    b.write_u8(static_cast<std::uint8_t>(faction));
    b.write_u8(race_id);
    b.write_u8(class_id);
    b.write_u8(appearance.body_type);
    b.write_u8(appearance.skin_tone);
    b.write_u8(appearance.head);
    b.write_u8(appearance.hair_style);
    b.write_u8(appearance.hair_color);
    b.write_u8(appearance.beard);
    b.write_f32(entity.position.x);
    b.write_f32(entity.position.y);
    b.write_u8(facing_to_wire(entity.position.facing));
    b.write_f32(speed(entity));
    b.write_u8(is_ghost(entity) ? 1 : 0);
    return packet;
}

}  // namespace tf::movement
