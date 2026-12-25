#include "game/systems/s25_dungeons/dungeons.hpp"

#include "common/db/database.hpp"
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s02_characters.hpp"
#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s07_death.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s14_chat.hpp"
#include "game/core/contracts/s15_social.hpp"
#include "game/core/contracts/s17_zones.hpp"
#include "game/core/contracts/s19_moderation.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/core/contracts/s24_persistence.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <cmath>

namespace tf::s25 {

namespace {

constexpr std::uint64_t kCheckMs = 250;       // fights, doors, who stands at an entrance
constexpr std::uint64_t kSlowCheckMs = 1000;  // empty copies, the queue, group size
constexpr std::uint64_t kTurnMs = 60'000;     // to go in when a place is free (R27)
constexpr std::int64_t kHourSeconds = 3600;
constexpr float kFeetHalfWidth = 0.3f, kFeetHalfHeight = 0.15f;  // the box of 21
constexpr float kReviveHealth = 0.5f;

// What group size a creature is set to.
struct GroupScale : Component {
    int players = 0;
    float damage = 1.0f, mechanics = 1.0f;
};

bool contains(const std::vector<ObjectGuid>& list, ObjectGuid guid) {
    return std::find(list.begin(), list.end(), guid) != list.end();
}

bool has_exit(const DungeonPresence& presence) {
    return !is_instance_map(presence.exit.map_id) && (presence.exit.x != 0.0f || presence.exit.y != 0.0f);
}

}  // namespace

Dungeons::Dungeons(World& world, DungeonSettings settings, GroupSizeRules sizes, DungeonTexts texts,
                   std::vector<Dungeon> dungeons)
    : world_(world), settings_(std::move(settings)), sizes_(sizes), texts_(std::move(texts)) {
    for (auto& dungeon : dungeons) {
        const auto id = dungeon.id;
        dungeons_.emplace(id, Loaded{std::move(dungeon), std::nullopt});
    }
}

// The floors need 22 and the creatures 08: read on the first tick, with every
// system installed. One that is wrong stays closed and says why in the log.
void Dungeons::load() {
    loaded_ = true;
    auto* terrain = world_.services().get<ITerrain>();
    auto* creatures = world_.services().get<ICreatures>();
    auto* zones = world_.services().get<IZones>();
    if (!terrain || !creatures) return;
    for (auto& [id, dungeon] : dungeons_) {
        const Dungeon& data = dungeon.data;
        std::string error;
        const auto exists = [&](const CreatureSpot& spot) {
            if (creatures->info(spot.entry)) return true;
            error = data.key + ": creature " + std::to_string(spot.entry) + " does not exist";
            return false;
        };
        const bool known = std::all_of(data.bosses.begin(), data.bosses.end(), [&](const Boss& b) { return exists(b.spot); }) &&
                           std::all_of(data.packs.begin(), data.packs.end(), [&](const Pack& p) {
                               return std::all_of(p.creatures.begin(), p.creatures.end(), exists);
                           });
        if (known) dungeon.floors = Floors::load(*terrain, data, settings_.folder + "/" + data.key + ".json", error);
        if (!dungeon.floors) {
            metrics().increment("dungeon.content_errors");
            log::error("dungeon.invalid", {{"dungeon_id", id}, {"reason", error}});
            continue;
        }
        if (zones) {
            ZoneInfo zone;
            zone.zone_id = data.zone_id;
            zone.name = data.name;
            zone.min_level = data.min_level;
            zone.max_level = data.max_level;
            zone.sanctuary = true;  // the enemy is the dungeon
            zones->add_static_zone(zone);
        }
        log::info("dungeon.loaded", {{"dungeon_id", id}, {"bosses", data.bosses.size()}, {"packs", data.packs.size()}});
    }
}

// ------------------------------------------------------------- queries ---

Dungeons::Loaded* Dungeons::find_dungeon(std::uint32_t dungeon_id) {
    const auto it = dungeons_.find(dungeon_id);
    return it == dungeons_.end() ? nullptr : &it->second;
}

const Dungeons::Loaded* Dungeons::find_dungeon(std::uint32_t dungeon_id) const {
    return const_cast<Dungeons*>(this)->find_dungeon(dungeon_id);
}

Dungeons::Copy* Dungeons::copy_at(std::uint32_t map_id) {
    const auto it = copies_.find(map_id);
    return it == copies_.end() ? nullptr : &it->second;
}

const Dungeons::Copy* Dungeons::copy_at(std::uint32_t map_id) const { return const_cast<Dungeons*>(this)->copy_at(map_id); }

Dungeons::Copy* Dungeons::copy_for(const Player& player, std::uint32_t dungeon_id) {
    const auto* social = world_.services().get<ISocial>();
    const auto group = social ? social->group_id(player) : 0;
    // A group that broke up may have left them with a second one: the last opened.
    Copy* last = nullptr;
    for (auto& [map_id, copy] : copies_) {
        if (copy.dungeon_id != dungeon_id || copy.group_id != group) continue;
        if ((group != 0 || copy.owner == player.guid()) && (!last || copy.id > last->id)) last = &copy;
    }
    return last;
}

bool Dungeons::may_stay(const Player& player, const Copy& copy) const {
    if (const auto* moderation = world_.services().get<IModeration>(); moderation && moderation->is_gm_mode(player)) return true;
    if (copy.group_id == 0) return copy.owner == player.guid();
    const auto* social = world_.services().get<ISocial>();
    return social && social->group_id(player) == copy.group_id;
}

std::uint32_t Dungeons::dungeon_of_map(std::uint32_t map_id) const {
    const Copy* copy = copy_at(map_id);
    return copy ? copy->dungeon_id : 0;
}

std::optional<Position> Dungeons::exit_for(const Player& player) const {
    const auto* presence = player.get<DungeonPresence>();
    if (presence && presence->copy_id != 0 && has_exit(*presence)) return presence->exit;
    // It did not come in through the entrance (a GM brought it): that of its faction.
    const Loaded* dungeon = find_dungeon(dungeon_of_map(player.position.map_id));
    const auto* terrain = world_.services().get<ITerrain>();
    if (!dungeon || !terrain) return std::nullopt;
    const auto place = terrain->place(dungeon->data.entrances[static_cast<std::size_t>(player.faction)]);
    if (!place) return std::nullopt;
    return Position{place->map_id, place->x, place->y, Facing::south};
}

std::optional<Position> Dungeons::respawn_for(const Player& player) const {
    const Copy* copy = copy_at(player.position.map_id);
    const auto* terrain = world_.services().get<ITerrain>();
    return copy && terrain ? terrain->mark("", copy->respawn_mark, copy->map_id) : std::nullopt;
}

bool Dungeons::can_return(const Player& player) const {
    const auto* presence = player.get<DungeonPresence>();
    const Copy* copy = copy_at(player.position.map_id);
    return presence && copy && copy->id == presence->copy_id && may_stay(player, *copy);
}

float Dungeons::damage_multiplier(const Entity& creature) const {
    const auto* scale = creature.get<GroupScale>();
    return scale ? scale->damage : 1.0f;
}

float Dungeons::mechanic_multiplier(const Entity& creature) const {
    const auto* scale = creature.get<GroupScale>();
    return scale ? scale->mechanics : 1.0f;
}

// ------------------------------------------------------ enter and leave ---

bool Dungeons::at_entrance(const Player& player, const Dungeon& dungeon) const {
    const auto* terrain = world_.services().get<ITerrain>();
    const auto& key = dungeon.entrances[static_cast<std::size_t>(player.faction)];
    const auto place = terrain && !key.empty() ? terrain->place(key) : std::nullopt;
    return place && place->map_id == player.position.map_id &&
           std::hypot(place->x - player.position.x, place->y - player.position.y) <= settings_.entrance_range;
}

DungeonResult Dungeons::why_not_enter(Player& player, const Loaded* dungeon) const {
    if (!dungeon || !dungeon->floors) return DungeonResult::DUNGEON_NOT_AVAILABLE;
    if (const auto* death = world_.services().get<IDeath>(); death && death->is_dead(player)) return DungeonResult::DUNGEON_DEAD;
    if (const auto* combat = world_.services().get<ICombat>(); combat && combat->in_combat(player)) {
        return DungeonResult::DUNGEON_IN_COMBAT;
    }
    if (const auto* zones = world_.services().get<IZones>(); zones && zones->is_traveling(player)) {
        return DungeonResult::DUNGEON_NOT_AVAILABLE;
    }
    if (const auto* characters = world_.services().get<ICharacters>(); characters && characters->is_logging_out(player)) {
        return DungeonResult::DUNGEON_NOT_AVAILABLE;
    }
    if (!at_entrance(player, dungeon->data)) return DungeonResult::DUNGEON_TOO_FAR;
    if (player.level < dungeon->data.min_level) return DungeonResult::DUNGEON_LEVEL_TOO_LOW;
    return DungeonResult::DUNGEON_OK;
}

void Dungeons::handle_enter(Player& player, std::uint32_t dungeon_id) {
    Loaded* dungeon = find_dungeon(dungeon_id);
    const auto refuse = [&](DungeonResult result) {
        metrics().increment("dungeon.enter_refused." + std::to_string(static_cast<int>(result)));
        send_result(player, dungeon_id, result);
    };
    if (const auto result = why_not_enter(player, dungeon); result != DungeonResult::DUNGEON_OK) return refuse(result);

    auto& presence = player.get_or_add<DungeonPresence>();
    prune_entries(presence);
    Copy* copy = copy_for(player, dungeon_id);
    if (copy && copy->inside.size() >= kMaxGroup) return refuse(DungeonResult::DUNGEON_FULL);
    const bool is_new = !copy || !presence.entered.contains(copy->id);
    const auto since = db::unix_now() - kHourSeconds;
    const auto lately = std::count_if(presence.entered.begin(), presence.entered.end(), [&](const auto& e) { return e.second > since; });
    if (is_new && static_cast<std::uint64_t>(lately) >= settings_.max_new_copies_per_hour) return refuse(DungeonResult::DUNGEON_TOO_MANY);
    if (!copy) {
        if (!take_turn(player, dungeon_id)) return refuse(DungeonResult::DUNGEON_NOT_AVAILABLE);
        copy = open(player, *dungeon);
        if (!copy) return refuse(DungeonResult::DUNGEON_NOT_AVAILABLE);
    }
    const auto at = world_.services().get<ITerrain>()->mark("", copy->respawn_mark, copy->map_id);
    if (!at) return refuse(DungeonResult::DUNGEON_NOT_AVAILABLE);
    presence.exit = player.position;
    teleport(player, *at);  // on_map_changed does the rest
    send_result(player, dungeon_id, DungeonResult::DUNGEON_OK);
    log::info("dungeon.entered", {{"dungeon_id", dungeon_id}, {"copy_id", copy->id}, {"character_id", player.guid().counter()},
                                  {"character_level", static_cast<int>(player.level)}, {"players_inside", copy->inside.size()}});
}

void Dungeons::handle_leave(Player& player) {
    const Copy* copy = copy_at(player.position.map_id);
    if (!copy) return send_result(player, 0, DungeonResult::DUNGEON_NOT_AVAILABLE);
    const auto dungeon_id = copy->dungeon_id;
    if (const auto* death = world_.services().get<IDeath>(); death && death->is_dead(player)) {
        return send_result(player, dungeon_id, DungeonResult::DUNGEON_DEAD);
    }
    if (const auto* combat = world_.services().get<ICombat>(); combat && combat->in_combat(player)) {
        return send_result(player, dungeon_id, DungeonResult::DUNGEON_IN_COMBAT);
    }
    take_out(player, "left");
    send_result(player, dungeon_id, DungeonResult::DUNGEON_OK);
}

void Dungeons::handle_reset(Player& player, std::uint32_t dungeon_id) {
    const Copy* copy = copy_for(player, dungeon_id);
    if (!copy || copy->owner != player.guid() || !copy->inside.empty()) {
        return send_result(player, dungeon_id, DungeonResult::DUNGEON_NOT_AVAILABLE);
    }
    close(copy->map_id, "reset");
    send_result(player, dungeon_id, DungeonResult::DUNGEON_OK);
}

void Dungeons::teleport(Player& player, const Position& to) {
    if (auto* zones = world_.services().get<IZones>(); zones && zones->teleport(player, to)) return;
    if (auto* visibility = world_.services().get<IVisibility>()) visibility->relocate(player, to);
}

void Dungeons::take_out(Player& player, const char* reason) {
    const auto exit = exit_for(player);
    auto* terrain = world_.services().get<ITerrain>();
    const auto home = terrain ? terrain->start_location(player.race_id) : std::nullopt;
    if (!exit && !home) return;
    if (auto* death = world_.services().get<IDeath>(); death && death->is_dead(player)) death->resurrect(player, kReviveHealth);
    log::info("dungeon.taken_out", {{"dungeon_id", dungeon_of_map(player.position.map_id)}, {"reason", reason},
                                    {"character_id", player.guid().counter()}});
    teleport(player, exit ? *exit : Position{home->map_id, home->x, home->y, Facing::south});
}

// However it comes in: through the entrance, back from a disconnection or
// brought by a GM.
void Dungeons::arrive(Player& player, Copy& copy) {
    if (!contains(copy.inside, player.guid())) copy.inside.push_back(player.guid());
    copy.empty_since_ms = 0;
    auto& presence = player.get_or_add<DungeonPresence>();
    if (presence.copy_id != copy.id && !has_exit(presence)) {
        if (const auto exit = exit_for(player)) presence.exit = *exit;
    }
    presence.copy_id = copy.id;
    presence.dungeon_id = copy.dungeon_id;
    presence.entered.try_emplace(copy.id, db::unix_now());
    presence.kick_at_ms.reset();
    presence.state_pending = true;
    if (auto* persistence = world_.services().get<IPersistence>()) persistence->request_save(player);
}

void Dungeons::depart(const Player& player, Copy& copy) {
    if (std::erase(copy.inside, player.guid()) == 0) return;
    if (copy.inside.empty()) copy.empty_since_ms = world_.now_ms();
}

void Dungeons::on_entered_world(Player& player) {
    if (auto* presence = player.get<DungeonPresence>()) presence->last_offer.clear();  // the new client has not seen it
    if (Copy* copy = copy_at(player.position.map_id)) return arrive(player, *copy);
    if (auto* presence = player.get<DungeonPresence>()) {  // its copy closed: 02 has put it outside
        presence->copy_id = 0;
        presence->exit = Position{};
    }
}

// It keeps its place: `copy_id` is saved, and it comes back here if it can.
void Dungeons::on_leaving_world(Player& player) {
    if (Copy* copy = copy_at(player.position.map_id)) depart(player, *copy);
}

void Dungeons::on_map_changed(Player& player) {
    Copy* now = copy_at(player.position.map_id);
    for (auto& [map_id, copy] : copies_) {
        if (&copy != now) depart(player, copy);
    }
    if (now) return arrive(player, *now);
    auto* presence = player.get<DungeonPresence>();
    if (!presence || presence->copy_id == 0) return;
    presence->copy_id = 0;
    presence->exit = Position{};
    presence->kick_at_ms.reset();
    presence->state_pending = true;
    if (auto* persistence = world_.services().get<IPersistence>()) persistence->request_save(player);
}

// The copy follows the group: whoever forms one takes theirs along, and if the
// group breaks up it stays with the leader, or with whoever is inside.
void Dungeons::on_group_changed(std::uint32_t group_id) {
    const auto* social = world_.services().get<ISocial>();
    if (!social || group_id == 0) return;
    auto members = social->group_members(group_id);
    if (members.empty()) {
        for (auto& [map_id, copy] : copies_) {
            if (copy.group_id != group_id) continue;
            copy.group_id = 0;
            if (!copy.inside.empty() && !contains(copy.inside, copy.owner)) copy.owner = copy.inside.front();
        }
        return;
    }
    const auto leader = social->group_leader(group_id);
    std::stable_partition(members.begin(), members.end(), [&](ObjectGuid guid) { return guid == leader; });
    std::vector<std::uint32_t> taken;  // dungeons the group already has a copy of
    for (auto& [map_id, copy] : copies_) {
        if (copy.group_id != group_id) continue;
        copy.owner = leader;
        taken.push_back(copy.dungeon_id);
    }
    std::vector<Copy*> newest;
    for (auto& [map_id, copy] : copies_) newest.push_back(&copy);
    std::sort(newest.begin(), newest.end(), [](const Copy* a, const Copy* b) { return a->id > b->id; });
    for (const auto member : members) {
        for (Copy* copy : newest) {
            if (copy->group_id != 0 || copy->owner != member) continue;
            if (std::find(taken.begin(), taken.end(), copy->dungeon_id) != taken.end()) continue;
            copy->group_id = group_id;
            copy->owner = leader;
            taken.push_back(copy->dungeon_id);
        }
    }
}

// -------------------------------------------------- opening and closing ---

std::uint32_t Dungeons::free_map(std::uint32_t dungeon_id) const {
    for (std::uint32_t map_id = dungeon_id * kMapsPerDungeon; map_id < (dungeon_id + 1) * kMapsPerDungeon; ++map_id) {
        if (!copies_.contains(map_id)) return map_id;
    }
    return 0;
}

Dungeons::Copy* Dungeons::open(const Player& player, Loaded& dungeon) {
    auto* terrain = world_.services().get<ITerrain>();
    const Dungeon& data = dungeon.data;
    const auto map_id = free_map(data.id);
    const auto closed = data.closed_at_start();
    if (map_id == 0 || !terrain->add_static_map(map_id, dungeon.floors->with_closed(*terrain, data, closed))) {
        log::error("dungeon.open_failed", {{"dungeon_id", data.id}, {"reason", "no_map"}});
        return nullptr;
    }
    Copy& copy = copies_[map_id];
    copy.map_id = map_id;
    copy.id = static_cast<std::uint64_t>(db::unix_now()) * 1'000'000 + ++next_copy_;
    copy.dungeon_id = data.id;
    copy.closed = copy.shown = closed;
    copy.opened_ms = copy.empty_since_ms = world_.now_ms();
    copy.owner = player.guid();
    if (const auto* social = world_.services().get<ISocial>()) {
        copy.group_id = social->group_id(player);
        if (copy.group_id != 0) copy.owner = social->group_leader(copy.group_id);
    }
    if (!populate(copy, data)) {
        close(map_id, "spawn_failed");
        return nullptr;
    }
    metrics().increment("dungeon.copies_opened");
    metrics().set("dungeon.open_copies", copies_.size());
    log::info("dungeon.opened", {{"dungeon_id", data.id}, {"copy_id", copy.id}, {"map", map_id}, {"open_copies", copies_.size()}});
    return &copy;
}

bool Dungeons::populate(Copy& copy, const Dungeon& data) {
    auto* terrain = world_.services().get<ITerrain>();
    auto* creatures = world_.services().get<ICreatures>();
    const auto spawn = [&](const CreatureSpot& spot, std::uint32_t pack_id) -> Creature* {
        const auto at = terrain->mark("", spot.mark, copy.map_id);
        SpawnRequest request;
        request.entry = spot.entry;
        request.level = spot.level;
        request.pack_id = pack_id;
        if (at) request.position = *at;
        Creature* creature = at ? creatures->spawn_at(request) : nullptr;
        if (creature) {
            copy.creatures.push_back(creature->guid());
        } else {
            log::error("dungeon.spawn_failed", {{"dungeon_id", data.id}, {"entry", spot.entry}, {"mark", spot.mark}});
        }
        return creature;
    };
    for (const auto& pack : data.packs) {
        // Far from the pack ids of the world (08), and different in each copy.
        const std::uint32_t pack_id = 0x4000'0000u + (++next_pack_ & 0x3FFF'FFFFu);
        for (const auto& creature : pack.creatures) spawn(creature, pack_id);
    }
    for (const auto& boss : data.bosses) {
        const Creature* creature = spawn(boss.spot, 0);
        if (!creature) return false;  // a dungeon without its boss cannot be finished
        BossState state;
        state.guid = creature->guid();
        copy.bosses.push_back(state);
    }
    return true;
}

void Dungeons::close(std::uint32_t map_id, const char* reason) {
    // Nobody stays on a map that goes away.
    std::vector<ObjectGuid> left;
    world_.for_each_player([&](Player& player) {
        if (player.position.map_id == map_id) left.push_back(player.guid());
    });
    for (const auto guid : left) {
        if (Player* player = world_.find_player(guid)) take_out(*player, "closed");
    }
    if (auto* creatures = world_.services().get<ICreatures>()) creatures->despawn_map(map_id);
    if (auto* terrain = world_.services().get<ITerrain>()) terrain->remove_static_map(map_id);
    const Copy& copy = copies_.at(map_id);
    const auto killed = std::count_if(copy.bosses.begin(), copy.bosses.end(), [](const BossState& b) { return b.killed; });
    log::info("dungeon.closed", {{"dungeon_id", copy.dungeon_id}, {"copy_id", copy.id}, {"map", map_id}, {"reason", reason},
                                 {"bosses_killed", killed}, {"seconds", (world_.now_ms() - copy.opened_ms) / 1000}});
    metrics().increment("dungeon.copies_closed");
    copies_.erase(map_id);
    metrics().set("dungeon.open_copies", copies_.size());
}

// R27: with every copy taken, first come first served. Whoever asks and has to
// wait keeps its place while it stays at the entrance.
bool Dungeons::take_turn(Player& player, std::uint32_t dungeon_id) {
    const auto mine = std::find_if(waiting_.begin(), waiting_.end(), [&](const Waiting& w) { return w.player == player.guid(); });
    const auto ahead = static_cast<std::size_t>(mine - waiting_.begin());
    if (copies_.size() + ahead < settings_.max_copies) {
        if (mine != waiting_.end()) waiting_.erase(mine);
        return true;
    }
    if (mine == waiting_.end()) {
        waiting_.push_back({player.guid(), dungeon_id, 0});
        metrics().increment("dungeon.waiting");
    } else {
        mine->dungeon_id = dungeon_id;
    }
    tell(player, texts_.waiting, "{position}", ahead + 1);
    return false;
}

// The offer sent again tells the first ones waiting that they can go in now.
void Dungeons::update_queue() {
    const auto now = world_.now_ms();
    std::erase_if(waiting_, [&](const Waiting& w) {
        const Player* player = world_.find_player(w.player);
        const auto* presence = player ? player->get<DungeonPresence>() : nullptr;
        return !presence || presence->offered != w.dungeon_id || (w.turn_ends_ms != 0 && now >= w.turn_ends_ms);
    });
    for (std::size_t i = 0; i < waiting_.size() && copies_.size() + i < settings_.max_copies; ++i) {
        if (waiting_[i].turn_ends_ms != 0) continue;
        waiting_[i].turn_ends_ms = now + kTurnMs;
        Player& player = *world_.find_player(waiting_[i].player);
        player.get<DungeonPresence>()->last_offer.clear();
        tell(player, texts_.your_turn, "{seconds}", kTurnMs / 1000);
    }
}

// ------------------------------------------------------- inside a copy ---

int Dungeons::group_size(const Copy& copy) const {
    const auto* moderation = world_.services().get<IModeration>();
    int players = 0;
    for (const auto guid : copy.inside) {
        const Player* player = world_.find_player(guid);
        if (player && !(moderation && moderation->is_gm_mode(*player))) ++players;
    }
    return std::clamp(players, 1, static_cast<int>(kMaxGroup));
}

void Dungeons::scale_to_group(Creature& creature, int players) {
    auto& scale = creature.get_or_add<GroupScale>();
    if (scale.players == players) return;
    scale.players = players;
    const auto* creatures = world_.services().get<ICreatures>();
    const auto* info = creatures ? creatures->info(creature.entry) : nullptr;
    const auto& rules = sizes_.of_rank(info ? info->rank : 0);
    const auto index = static_cast<std::size_t>(players - 1);
    scale.damage = rules.damage[index];
    scale.mechanics = sizes_.mechanics[index];
    if (auto* stats = world_.services().get<IUnitStats>()) stats->set_health_scale(creature, rules.health[index]);
}

// When a fight starts, for however many are inside. While it lasts update() only
// takes it up, with whoever comes in: never down.
void Dungeons::on_entered_combat(ObjectGuid unit) {
    Creature* creature = world_.find_creature(unit);
    const Copy* copy = creature ? copy_at(creature->position.map_id) : nullptr;
    if (copy) scale_to_group(*creature, group_size(*copy));
}

void Dungeons::on_creature_killed(const CreatureKilled& event) {
    for (auto& [map_id, copy] : copies_) {
        const auto boss = std::find_if(copy.bosses.begin(), copy.bosses.end(),
                                       [&](const BossState& b) { return b.guid == event.creature && !b.killed; });
        if (boss == copy.bosses.end()) continue;
        Loaded& dungeon = *find_dungeon(copy.dungeon_id);
        const Boss& data = dungeon.data.bosses[static_cast<std::size_t>(boss - copy.bosses.begin())];
        boss->killed = true;
        const auto fight_ms = boss->fighting_since_ms ? world_.now_ms() - *boss->fighting_since_ms : 0;
        boss->fighting_since_ms.reset();
        boss->sealed = false;
        copy.closed &= ~dungeon.data.bits(data.opens);
        if (!data.checkpoint.empty()) copy.respawn_mark = data.checkpoint;
        apply_doors(copy, dungeon);
        ask_for_state(copy);
        metrics().increment("dungeon.bosses_killed");
        log::info("dungeon.boss_killed", {{"dungeon_id", copy.dungeon_id}, {"copy_id", copy.id}, {"entry", event.entry},
                                          {"group_size", group_size(copy)}, {"fight_ms", fight_ms}});
        if (std::all_of(copy.bosses.begin(), copy.bosses.end(), [](const BossState& b) { return b.killed; })) {
            metrics().increment("dungeon.completed");
            log::info("dungeon.completed", {{"dungeon_id", copy.dungeon_id}, {"copy_id", copy.id}, {"group_size", group_size(copy)},
                                            {"deaths", copy.deaths}, {"seconds", (world_.now_ms() - copy.opened_ms) / 1000}});
        }
        return;
    }
}

void Dungeons::on_player_died(ObjectGuid guid) {
    const Player* player = world_.find_player(guid);
    Copy* copy = player ? copy_at(player->position.map_id) : nullptr;
    if (!copy) return;
    ++copy->deaths;
    metrics().increment("dungeon.deaths");
}

// The doors of a boss room close a moment after the fight starts and open when
// it ends, however it ends: the dead cannot come back in meanwhile.
void Dungeons::update_bosses(Copy& copy, Loaded& dungeon) {
    const auto* creatures = world_.services().get<ICreatures>();
    for (auto& boss : copy.bosses) {
        if (boss.killed) continue;
        const Creature* creature = world_.find_creature(boss.guid);
        const bool fighting = creature && creatures && creatures->in_combat(*creature);
        if (!fighting) {
            boss.fighting_since_ms.reset();
            boss.sealed = false;
            continue;
        }
        if (!boss.fighting_since_ms) boss.fighting_since_ms = world_.now_ms();
        if (world_.now_ms() - *boss.fighting_since_ms >= settings_.seal_ms) boss.sealed = true;
    }
    apply_doors(copy, dungeon);
}

void Dungeons::apply_doors(Copy& copy, Loaded& dungeon) {
    DoorSet closed = copy.closed;
    for (std::size_t i = 0; i < copy.bosses.size(); ++i) {
        if (copy.bosses[i].sealed) closed |= dungeon.data.bits(dungeon.data.bosses[i].seals);
    }
    if (closed == copy.shown) return;
    auto* terrain = world_.services().get<ITerrain>();
    const bool closing = (closed & ~copy.shown) != 0;
    copy.shown = closed;
    terrain->replace_static_map(copy.map_id, dungeon.floors->with_closed(*terrain, dungeon.data, closed));
    if (closing) free_from_doors(copy, dungeon);
}

// Whoever stood in a door that closed goes in with the rest, not into the wall.
void Dungeons::free_from_doors(Copy& copy, const Loaded& dungeon) {
    const auto* terrain = world_.services().get<ITerrain>();
    const auto stuck = [&](const Position& p) {
        for (const float dx : {-kFeetHalfWidth, kFeetHalfWidth}) {
            for (const float dy : {-kFeetHalfHeight, kFeetHalfHeight}) {
                if (!terrain->is_walkable(p.map_id, p.x + dx, p.y + dy)) return true;
            }
        }
        return false;
    };
    std::vector<Player*> players;
    for (const auto guid : copy.inside) {
        if (Player* player = world_.find_player(guid); player && stuck(player->position)) players.push_back(player);
    }
    if (players.empty()) return;
    std::string room = copy.respawn_mark;
    for (std::size_t i = 0; i < copy.bosses.size(); ++i) {
        if (copy.bosses[i].sealed) room = dungeon.data.bosses[i].spot.mark;
    }
    const auto inside = terrain->mark("", room, copy.map_id);
    if (!inside) return;
    const Reach reach(*terrain, copy.map_id, *inside);
    for (Player* player : players) {
        if (const auto at = reach.nearest(player->position.x, player->position.y)) teleport(*player, *at);
    }
}

// Whoever is no longer of the group has a minute before it is taken out.
void Dungeons::update_kicks(Copy& copy) {
    const auto now = world_.now_ms();
    for (const auto guid : std::vector<ObjectGuid>(copy.inside)) {
        Player* player = world_.find_player(guid);
        if (!player) continue;
        auto& presence = player->get_or_add<DungeonPresence>();
        if (may_stay(*player, copy)) {
            presence.kick_at_ms.reset();
        } else if (!presence.kick_at_ms) {
            presence.kick_at_ms = now + settings_.kick_ms;
            tell(*player, texts_.leave_group, "{seconds}", settings_.kick_ms / 1000);
        } else if (now >= *presence.kick_at_ms) {
            take_out(*player, "not_in_group");
        }
    }
}

// ---------------------------------------------------------------- tick ---

void Dungeons::update() {
    if (!loaded_) load();
    const auto now = world_.now_ms();
    if (now >= next_check_ms_) {
        next_check_ms_ = now + kCheckMs;
        for (auto& [map_id, copy] : copies_) {
            update_bosses(copy, *find_dungeon(copy.dungeon_id));
            update_kicks(copy);
        }
        world_.for_each_player([&](Player& player) { update_offer(player); });
    }
    if (now >= next_slow_check_ms_) {
        next_slow_check_ms_ = now + kSlowCheckMs;
        std::vector<std::uint32_t> empty;
        const auto* creatures = world_.services().get<ICreatures>();
        const auto* combat = world_.services().get<ICombat>();
        std::size_t players = 0;
        for (auto& [map_id, copy] : copies_) {
            players += copy.inside.size();
            if (copy.inside.empty()) {
                if (now - copy.empty_since_ms >= settings_.empty_ms) empty.push_back(map_id);
                continue;
            }
            const int size = group_size(copy);
            for (const auto guid : copy.creatures) {
                Creature* creature = world_.find_creature(guid);
                if (!creature) continue;
                const bool fighting = (creatures && creatures->in_combat(*creature)) || (combat && combat->in_combat(*creature));
                const auto* scale = creature->get<GroupScale>();
                if (fighting && scale && size <= scale->players) continue;
                if (const auto* stats = world_.services().get<IUnitStats>(); stats && !stats->is_alive(*creature)) continue;
                scale_to_group(*creature, size);
            }
        }
        for (const auto map_id : empty) close(map_id, "empty");
        update_queue();
        metrics().set("dungeon.open_copies", copies_.size());
        metrics().set("dungeon.players_inside", players);
    }
    world_.for_each_player([&](Player& player) {
        auto* presence = player.get<DungeonPresence>();
        if (!presence || !presence->state_pending) return;
        presence->state_pending = false;
        send_state(player);
    });
}

void Dungeons::prune_entries(DungeonPresence& presence) const {
    const auto now = db::unix_now();
    std::erase_if(presence.entered, [&](const auto& entry) {
        // One that is still open stays: going back to it is never a new one.
        const bool open = std::any_of(copies_.begin(), copies_.end(), [&](const auto& c) { return c.second.id == entry.first; });
        return !open && now - entry.second >= kHourSeconds;
    });
}

// ------------------------------------------------------------- packets ---

void Dungeons::update_offer(Player& player) {
    const Loaded* here = nullptr;
    if (!is_instance_map(player.position.map_id)) {
        for (const auto& [id, dungeon] : dungeons_) {
            if (dungeon.floors && at_entrance(player, dungeon.data)) here = &dungeon;
        }
    }
    auto* presence = player.get<DungeonPresence>();
    if (!here && (!presence || presence->offered == 0)) return;
    if (!presence) presence = &player.add<DungeonPresence>();

    ByteBuffer payload;
    if (here) {
        const Copy* copy = copy_for(player, here->data.id);
        const auto killed = copy ? std::count_if(copy->bosses.begin(), copy->bosses.end(), [](const BossState& b) { return b.killed; }) : 0;
        payload.write_u32(here->data.id);
        payload.write_string(here->data.name);
        payload.write_string(here->data.description);
        payload.write_u8(here->data.min_level);
        payload.write_u8(here->data.max_level);
        payload.write_u8(static_cast<std::uint8_t>(copy ? copy->inside.size() : 0));
        payload.write_u8(static_cast<std::uint8_t>(killed));
        payload.write_u8(static_cast<std::uint8_t>(here->data.bosses.size()));
    } else {
        payload.write_u32(0);
        payload.write_string("");
        payload.write_string("");
        for (int i = 0; i < 5; ++i) payload.write_u8(0);
    }
    presence->offered = here ? here->data.id : 0;
    const std::vector<std::uint8_t> bytes(payload.data().begin(), payload.data().end());
    if (bytes == presence->last_offer) return;
    presence->last_offer = bytes;
    world_.send_to(player, {Opcode::SMSG_DUNGEON_OFFER, std::move(payload)});
}

void Dungeons::send_result(const Player& player, std::uint32_t dungeon_id, DungeonResult result) {
    ByteBuffer payload;
    payload.write_u32(dungeon_id);
    payload.write_u8(static_cast<std::uint8_t>(result));
    world_.send_to(player, {Opcode::SMSG_DUNGEON_RESULT, std::move(payload)});
}

void Dungeons::tell(Player& player, std::string text, std::string_view what, std::uint64_t number) {
    if (const auto at = text.find(what); at != std::string::npos) text.replace(at, what.size(), std::to_string(number));
    if (auto* chat = world_.services().get<IChat>()) chat->send_system(player, text);
}

void Dungeons::ask_for_state(const Copy& copy) {
    for (const auto guid : copy.inside) {
        if (Player* player = world_.find_player(guid)) player->get_or_add<DungeonPresence>().state_pending = true;
    }
}

void Dungeons::send_state(Player& player) {
    ByteBuffer payload;
    const Copy* copy = copy_at(player.position.map_id);
    if (!copy) {
        payload.write_u32(0);
        payload.write_string("");
        payload.write_u8(0);
        payload.write_u8(0);
    } else {
        const Dungeon& data = find_dungeon(copy->dungeon_id)->data;
        const auto* creatures = world_.services().get<ICreatures>();
        payload.write_u32(data.id);
        payload.write_string(data.name);
        payload.write_u8(static_cast<std::uint8_t>(copy->inside.size()));
        payload.write_u8(static_cast<std::uint8_t>(data.bosses.size()));
        for (std::size_t i = 0; i < data.bosses.size(); ++i) {
            const auto* info = creatures ? creatures->info(data.bosses[i].spot.entry) : nullptr;
            payload.write_u32(data.bosses[i].spot.entry);
            payload.write_string(info ? info->name : std::string());
            payload.write_u8(copy->bosses[i].killed ? 1 : 0);
        }
    }
    world_.send_to(player, {Opcode::SMSG_DUNGEON_STATE, std::move(payload)});
}

}  // namespace tf::s25
