#include "game/systems/s04_experience/experience.hpp"

#include "common/db/database.hpp"
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s17_zones.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/core/kill_credit.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <string>

namespace tf::s04 {

namespace {

constexpr std::chrono::milliseconds kRestCheckInterval{1000};

std::uint32_t whole(double rest) { return rest <= 0.0 ? 0u : static_cast<std::uint32_t>(std::floor(rest + 1e-6)); }

const char* source_name(XpSource source) {
    switch (source) {
        case XpSource::creature: return "creature";
        case XpSource::exploration: return "exploration";
        case XpSource::gathering: return "gathering";
        case XpSource::crafting: return "crafting";
        case XpSource::breach_battle: return "breach_battle";
        case XpSource::quest: return "quest";
        case XpSource::gm: return "gm";
    }
    return "unknown";
}

// What the client shows in SMSG_LEVELUP_INFO: totals before and after 03 recalculates.
struct StatSnapshot {
    std::int64_t health = 0;
    std::int64_t power = 0;
    std::array<std::int64_t, 5> stats{};
};

StatSnapshot snapshot_stats(const IUnitStats* stats, const Player& player) {
    StatSnapshot s;
    if (!stats) return s;
    s.health = stats->max_health(player);
    s.power = stats->max_power(player);
    for (std::uint8_t i = 0; i < s.stats.size(); ++i) s.stats[i] = stats->stat(player, static_cast<Stat>(i));
    return s;
}

std::uint8_t crossed(std::uint8_t from, std::uint8_t to, std::uint8_t every) {
    std::uint8_t n = 0;
    for (int level = from + 1; level <= to; ++level) n += level % every == 0 ? 1 : 0;
    return n;
}

}  // namespace

Experience::Experience(World& world, XpRules rules)
    : world_(world), rules_(std::move(rules)), start_unix_s_(static_cast<std::uint64_t>(db::unix_now())) {}

std::uint64_t Experience::now_s() const { return start_unix_s_ + world_.now_ms() / 1000; }

std::uint32_t Experience::xp(const Player& player) const {
    const auto* state = player.get<XpState>();
    return state ? state->xp : 0;
}

std::uint32_t Experience::rest_xp(const Player& player) const {
    const auto* state = player.get<XpState>();
    return state ? whole(settled_rest(player, *state, now_s())) : 0;
}

// ------------------------------------------------------------- grants ---

std::uint32_t Experience::grant_xp(Player& player, std::uint32_t amount, XpSource source, std::uint32_t context) {
    return grant(player, amount, source, context);
}

std::uint32_t Experience::grant(Player& player, std::uint32_t amount, XpSource source, std::uint64_t source_ref, GroupShare group) {
    if (amount == 0 || player.level >= rules_.max_level) return 0;  // R13: no XP at the max level
    auto& state = player.get_or_add<XpState>();

    // 2. racial bonus (R10), before rest and never doubled by it.
    const std::uint32_t racial = static_cast<std::uint32_t>(
        static_cast<std::uint64_t>(amount) * rules_.race_bonus_pct(player.race_id) / 100);
    // 3. rest, creatures only (R11): min(reserve, base without the racial bonus).
    std::uint32_t rest_bonus = 0;
    if (source == XpSource::creature) {
        settle_rest(player, state);
        rest_bonus = std::min(whole(state.rest_xp), amount);
        state.rest_xp = std::max(0.0, state.rest_xp - rest_bonus);
        if (rest_bonus > 0) metrics().increment("rest_xp_consumed_total", rest_bonus);
    }
    const std::uint32_t total = amount + racial + rest_bonus;

    // 4. add and level up as many times as needed (R13). 64 bits: no overflow.
    const std::uint8_t old_level = player.level;
    std::uint64_t pool = static_cast<std::uint64_t>(state.xp) + total;
    while (player.level < rules_.max_level && pool >= rules_.xp_for_next_level(player.level)) {
        pool -= rules_.xp_for_next_level(player.level);
        ++player.level;
    }
    if (player.level >= rules_.max_level) pool = 0;
    state.xp = static_cast<std::uint32_t>(pool);

    ByteBuffer payload;
    payload.write_u32(total);
    payload.write_u8(static_cast<std::uint8_t>(source));
    payload.write_u64(source_ref);
    payload.write_u32(rest_bonus);
    payload.write_u32(racial);
    payload.write_u32(group.bonus);  // already inside the total
    payload.write_u32(state.xp);
    payload.write_u32(whole(state.rest_xp));
    world_.send_to(player, {Opcode::SMSG_XP_GAINED, std::move(payload)});

    metrics().increment(std::string("xp_granted_total.") + source_name(source), total);
    const bool sampled = source != XpSource::creature || creature_grants_++ % 10 == 0;
    if (sampled) {
        log::info("xp.granted", {{"character_id", player.guid().counter()},
                                 {"character_level", static_cast<std::int64_t>(old_level)},
                                 {"source", source_name(source)},
                                 {"source_ref", source_ref},
                                 {"base", static_cast<std::int64_t>(amount)},
                                 {"racial", static_cast<std::int64_t>(racial)},
                                 {"rest", static_cast<std::int64_t>(rest_bonus)},
                                 {"group_size", static_cast<std::int64_t>(group.size)},
                                 {"total", static_cast<std::int64_t>(total)}});
    }
    world_.events().publish(XpGained{player.guid(), total, source});

    if (player.level != old_level) apply_level_change(player, old_level);
    return total;
}

void Experience::set_level(Player& player, std::uint8_t level) {
    level = std::clamp<std::uint8_t>(level, 1, rules_.max_level);
    auto& state = player.get_or_add<XpState>();
    settle_rest(player, state);
    state.xp = 0;
    if (level == player.level) {
        send_state(player);
        return;
    }
    const std::uint8_t old_level = player.level;
    player.level = level;
    apply_level_change(player, old_level);
}

// Level-up flow (R14, R15): keep the reserve in absolute XP but clip it to the
// new cap, let 03 recalculate (it listens to LevelUp), tell the player what
// changed and the players around (visual).
void Experience::apply_level_change(Player& player, std::uint8_t old_level) {
    auto& state = player.get_or_add<XpState>();
    state.rest_xp = std::min(state.rest_xp, rules_.rest_cap(player.level));

    auto* stats = world_.services().get<IUnitStats>();
    const std::uint8_t new_level = player.level;
    player.level = old_level;  // the "before" totals are the ones of the old level
    const StatSnapshot before = snapshot_stats(stats, player);
    player.level = new_level;
    world_.events().publish(LevelUp{player.guid(), old_level, new_level});
    const StatSnapshot after = snapshot_stats(stats, player);

    if (new_level > old_level) {
        ByteBuffer info;
        info.write_u8(new_level);
        info.write_i32(static_cast<std::int32_t>(after.health - before.health));
        info.write_i32(static_cast<std::int32_t>(after.power - before.power));
        info.write_u8(static_cast<std::uint8_t>(after.stats.size()));
        for (std::size_t i = 0; i < after.stats.size(); ++i) {
            info.write_i32(static_cast<std::int32_t>(after.stats[i] - before.stats[i]));
        }
        info.write_u8(crossed(old_level, new_level, 2));   // trainer abilities on even levels
        info.write_u8(crossed(old_level, new_level, 10));  // talents at 10, 20... (06)
        world_.send_to(player, {Opcode::SMSG_LEVELUP_INFO, std::move(info)});

        ByteBuffer visual;
        visual.write_u64(player.guid().raw);
        visual.write_u8(new_level);
        Packet packet{Opcode::SMSG_LEVELUP_VISUAL, std::move(visual)};
        if (auto* visibility = world_.services().get<IVisibility>()) {
            visibility->send_to_nearby(player, packet, true);
        } else {
            world_.send_to(player, std::move(packet));
        }
        metrics().increment("level_up_total", static_cast<std::uint64_t>(new_level - old_level));
        if (new_level >= rules_.max_level) metrics().increment("characters_reached_max_level_total");
    }
    log::info("level.up", {{"character_id", player.guid().counter()},
                           {"class", static_cast<std::int64_t>(player.class_id)},
                           {"race", static_cast<std::int64_t>(player.race_id)},
                           {"old_level", static_cast<std::int64_t>(old_level)},
                           {"new_level", static_cast<std::int64_t>(new_level)}});
    send_state(player);
}

// ------------------------------------------------------------- sources ---

void Experience::on_creature_killed(const CreatureKilled& event) {
    // R5 and R17: who has the right, or its group around the corpse.
    const auto players = kill_sharers(world_, event, rules_.group_range_tiles);
    if (players.empty()) return;

    std::uint8_t rank = 0;
    float modifier = 1.0f;
    if (auto* creatures = world_.services().get<ICreatures>()) {
        if (const CreatureInfo* info = creatures->info(event.entry)) {
            if (info->no_xp) return;  // R6
            rank = info->rank;
            modifier = info->experience_modifier;
        }
    }
    // By the member of the highest level; if it is gray for them, nobody gets any.
    std::uint8_t top_level = 0;
    std::uint32_t level_sum = 0;
    for (const Player* player : players) {
        top_level = std::max(top_level, player->level);
        level_sum += player->level;
    }
    const std::uint32_t base = rules_.creature_kill_xp(top_level, event.level, rank, modifier);
    if (base == 0) {
        if (event.level <= rules_.gray_level(top_level)) metrics().increment("gray_kills_total");
        return;
    }
    if (players.size() > 1) metrics().increment("group_kills_total");
    for (Player* player : players) {
        const auto share = rules_.group_share(base, players.size(), player->level, level_sum);
        grant(*player, share.xp, XpSource::creature, event.creature.raw, {players.size(), share.bonus});
    }
}

void Experience::on_region_discovered(const RegionDiscovered& event) {
    Player* player = world_.find_player(event.player);
    if (!player) return;
    auto& state = player->get_or_add<XpState>();
    if (!state.discovered_regions.insert(event.region_id).second) return;  // R7: once per character
    log::info("region.discovered", {{"character_id", player->guid().counter()},
                                    {"region_id", static_cast<std::int64_t>(event.region_id)},
                                    {"region_level", static_cast<std::int64_t>(event.region_level)},
                                    {"character_level", static_cast<std::int64_t>(player->level)}});
    grant(*player, rules_.exploration_xp(player->level, event.region_level), XpSource::exploration, event.region_id);
}

void Experience::on_resource_gathered(const ResourceGathered& event) {
    Player* player = world_.find_player(event.player);
    if (!player) return;
    const auto color = static_cast<DifficultyColor>(event.difficulty_color);
    if (color == DifficultyColor::unknown) {
        metrics().increment("xp_profession_color_unknown_total");
        return;
    }
    grant(*player, rules_.gathering_xp(event.content_level, color), XpSource::gathering, event.node_entry);
}

void Experience::on_item_crafted(const ItemCrafted& event) {
    Player* player = world_.find_player(event.player);
    if (!player) return;
    const auto color = static_cast<DifficultyColor>(event.difficulty_color);
    if (color == DifficultyColor::unknown) {
        metrics().increment("xp_profession_color_unknown_total");
        return;
    }
    grant(*player, rules_.crafting_xp(event.content_level, color), XpSource::crafting, event.recipe_id);
}

// ---------------------------------------------------------------- rest ---

bool Experience::in_rest_area(const Player& player) const {
    const auto* zones = world_.services().get<IZones>();
    return zones && zones->is_rest_area(player.position);
}

double Experience::settled_rest(const Player& player, const XpState& state, std::uint64_t now) const {
    if (!state.resting || state.rest_updated_at == 0 || now <= state.rest_updated_at ||
        player.level >= rules_.max_level) {
        return state.rest_xp;
    }
    const double gained = rules_.rest_gain(player.level, now - state.rest_updated_at, true);
    return std::max(state.rest_xp, std::min(state.rest_xp + gained, rules_.rest_cap(player.level)));
}

void Experience::settle_rest(Player& player, XpState& state) {
    const auto now = now_s();
    state.rest_xp = settled_rest(player, state, now);
    state.rest_updated_at = now;
}

// Rest earned offline (R12): full rate if the character logged out in a rest
// area, a quarter outside. Computed once, from the saved timestamp.
void Experience::on_enter_world(Player& player) {
    auto& state = player.get_or_add<XpState>();
    const auto now = now_s();
    if (state.in_world) {  // its body never left (02, R43): that time was not offline
        settle_rest(player, state);
        return send_state(player);
    }
    if (state.rest_updated_at != 0 && now > state.rest_updated_at && player.level < rules_.max_level) {
        const double gained = rules_.rest_gain(player.level, now - state.rest_updated_at, state.resting);
        state.rest_xp = std::max(state.rest_xp, std::min(state.rest_xp + gained, rules_.rest_cap(player.level)));
    }
    state.rest_updated_at = now;
    state.resting = in_rest_area(player);
    state.in_world = true;
    send_state(player);
}

void Experience::update(std::chrono::milliseconds elapsed) {
    since_rest_check_ += elapsed;
    if (since_rest_check_ < kRestCheckInterval) return;
    since_rest_check_ = std::chrono::milliseconds(0);
    world_.for_each_player([this](Player& player) {
        auto* state = player.get<XpState>();
        if (!state || !state->in_world) return;
        const bool resting = in_rest_area(player);
        if (resting == state->resting) return;
        settle_rest(player, *state);  // what was earned with the old state
        state->resting = resting;
        send_state(player);
    });
}

void Experience::send_state(const Player& player) {
    const auto* state = player.get<XpState>();
    ByteBuffer payload;
    payload.write_u8(player.level);
    payload.write_u8(rules_.max_level);
    payload.write_u32(state ? state->xp : 0);
    payload.write_u32(rules_.xp_for_next_level(player.level));
    payload.write_u32(state ? whole(settled_rest(player, *state, now_s())) : 0);
    payload.write_u8(state && state->resting ? 1 : 0);
    world_.send_to(player, {Opcode::SMSG_XP_STATE, std::move(payload)});
}

}  // namespace tf::s04
