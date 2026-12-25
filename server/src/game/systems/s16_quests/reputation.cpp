#include "game/systems/s16_quests/reputation.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/game_events.hpp"
#include "game/core/kill_credit.hpp"
#include "game/world.hpp"

#include <algorithm>

namespace tf::s16 {

namespace {

Faction parse_side(const std::string& side) {
    if (side == "seal") return Faction::seal;
    if (side == "veil") return Faction::veil;
    return Faction::none;
}

Faction other_side(Faction side) {
    if (side == Faction::seal) return Faction::veil;
    if (side == Faction::veil) return Faction::seal;
    return Faction::none;
}

}  // namespace

// ------------------------------------------------------------- data ---

bool ReputationData::load(const nlohmann::json& data, std::string& error) {
    try {
        min_value = data.value("min_value", -42000);
        max_value = data.value("max_value", 42999);
        for (const auto& t : data.at("tiers")) {
            tiers.push_back({t.at("tier").get<std::uint8_t>(), t.at("min_value").get<std::int32_t>(), t.at("name").get<std::string>()});
        }
        std::sort(tiers.begin(), tiers.end(), [](const RepTier& a, const RepTier& b) { return a.min_value < b.min_value; });
        if (tiers.empty() || tiers.front().min_value > min_value) {
            error = "reputation tiers must cover min_value";
            return false;
        }
        for (const auto& f : data.at("factions")) {
            RepFaction faction;
            faction.id = f.at("id").get<std::uint32_t>();
            faction.name = f.at("name").get<std::string>();
            const auto kind = f.at("kind").get<std::string>();
            faction.kind = kind == "capital" ? RepKind::capital : kind == "major" ? RepKind::major : RepKind::neutral;
            faction.side = parse_side(f.value("side", std::string("none")));
            faction.race_id = f.value("race_id", std::uint8_t{0});
            faction.spillover_pct = f.value("spillover_pct", 0);
            if (faction.id == 0 || this->faction(faction.id)) {
                error = "duplicate or zero faction id " + std::to_string(faction.id);
                return false;
            }
            factions.push_back(std::move(faction));
        }
        const auto& s = data.at("start");
        start.own_capital = s.value("own_capital", 0);
        start.same_side_capital = s.value("same_side_capital", 0);
        start.enemy_capital = s.value("enemy_capital", 0);
        start.own_major = s.value("own_major", 0);
        start.enemy_major = s.value("enemy_major", 0);
        start.neutral = s.value("neutral", 0);
        for (const auto& k : data.value("kill", nlohmann::json::array())) {
            KillReputation kill;
            kill.creature_entry = k.at("creature_entry").get<std::uint32_t>();
            kill.faction_id = k.value("faction_id", 0u);
            kill.value = k.at("value").get<std::int32_t>();
            if (kill.faction_id != 0 && !faction(kill.faction_id)) {
                error = "kill reputation with unknown faction " + std::to_string(kill.faction_id);
                return false;
            }
            kills.push_back(kill);
        }
    } catch (const std::exception& e) {
        error = e.what();
        return false;
    }
    return true;
}

const RepFaction* ReputationData::faction(std::uint32_t id) const {
    for (const auto& f : factions) {
        if (f.id == id) return &f;
    }
    return nullptr;
}

const RepTier& ReputationData::tier_of(std::int32_t value) const {
    const RepTier* found = &tiers.front();
    for (const auto& tier : tiers) {
        if (value >= tier.min_value) found = &tier;
    }
    return *found;
}

std::int32_t ReputationData::start_value(const RepFaction& f, const Player& player) const {
    if (f.side == Faction::none) return start.neutral;
    const bool own_side = f.side == player.faction;
    if (f.kind == RepKind::major) return own_side ? start.own_major : start.enemy_major;
    if (!own_side) return start.enemy_capital;
    return f.race_id == player.race_id ? start.own_capital : start.same_side_capital;
}

bool ReputationData::visible_for(const RepFaction& f, const Player& player) const {
    return f.side == Faction::none || f.side == player.faction || f.kind == RepKind::major;
}

bool ReputationData::can_change(const RepFaction& f, const Player& player) const {
    return f.side == Faction::none || f.side == player.faction;
}

const char* rep_source_name(RepSource source) {
    switch (source) {
        case RepSource::quest: return "quest";
        case RepSource::kill: return "kill";
        case RepSource::battle: return "battle";
        case RepSource::spillover: return "spillover";
        case RepSource::other: return "other";
    }
    return "other";
}

// ---------------------------------------------------------- service ---

ReputationService::ReputationService(World& world, ReputationData data) : world_(world), data_(std::move(data)) {}

ReputationState& ReputationService::state(Player& player) {
    auto& state = player.get_or_add<ReputationState>();
    if (!state.initialized) {
        for (const auto& f : data_.factions) {
            if (!state.standing.contains(f.id)) state.standing[f.id] = data_.start_value(f, player);
        }
        state.initialized = true;
    }
    return state;
}

std::int32_t ReputationService::reputation(const Player& player, std::uint32_t faction_id) const {
    const RepFaction* f = data_.faction(faction_id);
    if (!f) return 0;
    if (const auto* state = player.get<ReputationState>()) {
        auto it = state->standing.find(faction_id);
        if (it != state->standing.end()) return it->second;
    }
    return data_.start_value(*f, player);
}

void ReputationService::modify_reputation(Player& player, std::uint32_t faction_id, std::int32_t delta) {
    change(player, faction_id, delta, RepSource::other);
}

std::string ReputationService::tier_name(std::int32_t value) const { return data_.tier_of(value).name; }

std::int32_t ReputationService::change(Player& player, std::uint32_t faction_id, std::int32_t delta, RepSource source) {
    const RepFaction* f = data_.faction(faction_id);
    if (!f || delta == 0 || !data_.can_change(*f, player)) return 0;  // R39
    auto& state = this->state(player);
    const std::int32_t old_value = state.standing[faction_id];
    const std::int32_t new_value = std::clamp(old_value + delta, data_.min_value, data_.max_value);  // R37
    const std::int32_t applied = new_value - old_value;
    if (applied != 0) {
        state.standing[faction_id] = new_value;
        const bool tier_changed = data_.tier_of(old_value).tier != data_.tier_of(new_value).tier;
        log::info("reputation.changed", {{"faction_id", faction_id}, {"delta", applied}, {"source", rep_source_name(source)},
                                         {"tier_changed", tier_changed}});
        metrics().increment("reputation.changed");
        ByteBuffer b;
        b.write_u32(faction_id);
        b.write_i32(new_value);
        b.write_i32(applied);
        world_.send_to(player, {Opcode::SMSG_REPUTATION_UPDATE, std::move(b)});
        world_.events().publish(ReputationChanged{player.guid(), faction_id, new_value});
    }
    // R38: raising a capital gives a share to the other capitals of its side,
    // once (the spillover does not spill over again).
    if (source != RepSource::spillover && delta > 0 && f->kind == RepKind::capital && f->spillover_pct > 0) {
        const std::int32_t share = delta * f->spillover_pct / 100;
        for (const auto& other : data_.factions) {
            if (other.id != f->id && other.kind == RepKind::capital && other.side == f->side && share > 0) {
                change(player, other.id, share, RepSource::spillover);
            }
        }
    }
    return applied;
}

void ReputationService::send_list(Player& player) {
    auto& state = this->state(player);
    std::vector<const RepFaction*> visible;
    for (const auto& f : data_.factions) {
        if (data_.visible_for(f, player)) visible.push_back(&f);
    }
    ByteBuffer b;
    b.write_u32(state.watched);
    b.write_u8(static_cast<std::uint8_t>(visible.size()));
    for (const RepFaction* f : visible) {
        b.write_u32(f->id);
        b.write_i32(state.standing[f->id]);
        b.write_u8(static_cast<std::uint8_t>(kRepFlagVisible | (state.watched == f->id ? kRepFlagWatched : 0)));
    }
    world_.send_to(player, {Opcode::SMSG_REPUTATION_LIST, std::move(b)});
}

void ReputationService::register_handlers() {
    world_.opcodes().add(Opcode::CMSG_SET_WATCHED_FACTION, SessionState::in_world, [this](Session& session, Packet& packet) {
        Player* player = world_.player_of(session);
        const auto faction_id = packet.payload.read_u32();
        if (!player || !faction_id) return;
        const RepFaction* f = data_.faction(*faction_id);
        if (*faction_id != 0 && (!f || !data_.visible_for(*f, *player))) return;  // R42: only visible ones
        state(*player).watched = *faction_id;
    });
}

void ReputationService::subscribe_events() {
    world_.events().subscribe<CreatureKilled>([this](const CreatureKilled& e) { on_creature_killed(e); });
}

void ReputationService::on_creature_killed(const CreatureKilled& event) {
    const auto players = kill_sharers(world_, event);
    for (const auto& kill : data_.kills) {
        if (kill.creature_entry != event.entry) continue;
        for (Player* player : players) {
            std::uint32_t faction_id = kill.faction_id;
            if (faction_id == 0) {  // the killer's own major faction
                for (const auto& f : data_.factions) {
                    if (f.kind == RepKind::major && f.side == player->faction) faction_id = f.id;
                }
            }
            if (faction_id != 0) change(*player, faction_id, kill.value, RepSource::kill);
        }
    }
}

CharacterPart ReputationService::character_part() const {
    CharacterPart part;
    part.name = "s16_quests.reputation";
    part.load = [](db::Database& db, ObjectGuid guid) -> CharacterPart::Apply {
        std::map<std::uint32_t, std::int32_t> standing;
        std::uint32_t watched = 0;
        auto q = db.prepare("SELECT faction_id, standing, flags FROM character_reputation WHERE character_guid = ?1");
        q.bind(1, static_cast<std::int64_t>(guid.counter()));
        while (q.step()) {
            const auto id = static_cast<std::uint32_t>(q.column_int(0));
            standing[id] = static_cast<std::int32_t>(q.column_int(1));
            if (q.column_int(2) & kRepFlagWatched) watched = id;
        }
        return [standing, watched](Player& player) {
            auto& state = player.get_or_add<ReputationState>();
            state.standing = standing;
            state.watched = watched;
            state.initialized = false;  // factions added to the data later get their start value
        };
    };
    part.snapshot = [](const Player& player) -> CharacterPart::Write {
        const auto* state = player.get<ReputationState>();
        if (!state) return {};
        const auto guid = static_cast<std::int64_t>(player.guid().counter());
        auto standing = state->standing;
        const auto watched = state->watched;
        return [guid, standing, watched](db::Database& db) {
            db.prepare("DELETE FROM character_reputation WHERE character_guid = ?1").bind(1, guid).run();
            for (const auto& [faction_id, value] : standing) {
                db.prepare("INSERT INTO character_reputation (character_guid, faction_id, standing, flags) VALUES (?1, ?2, ?3, ?4)")
                    .bind(1, guid)
                    .bind(2, faction_id)
                    .bind(3, value)
                    .bind(4, static_cast<int>(kRepFlagVisible | (watched == faction_id ? kRepFlagWatched : 0)))
                    .run();
            }
        };
    };
    part.erase = [](db::Database& db, ObjectGuid guid) {
        db.prepare("DELETE FROM character_reputation WHERE character_guid = ?1").bind(1, static_cast<std::int64_t>(guid.counter())).run();
    };
    return part;
}

}  // namespace tf::s16
