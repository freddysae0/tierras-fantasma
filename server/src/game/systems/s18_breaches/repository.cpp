#include "game/systems/s18_breaches/repository.hpp"

#include <algorithm>

namespace tf::breaches {

namespace {

std::int64_t as_int(std::uint64_t value) { return static_cast<std::int64_t>(value); }
Faction as_faction(std::int64_t value) { return static_cast<Faction>(value); }
std::int64_t as_int(Faction f) { return static_cast<std::int64_t>(f); }

}  // namespace

void apply_outcome(BrechaState& state, const BrechaOutcome& outcome, std::uint32_t battle_id) {
    if (outcome.flipped) {
        state.owner = outcome.new_owner;
        state.owned_since_battle = battle_id;
        state.grace_until_battle = battle_id + 1;  // one cycle of grace (R21)
        state.debuff_milli = 0;
        state.debuff_until_battle = 0;
    } else if (outcome.debuff_set_milli > 0) {
        state.debuff_milli = outcome.debuff_set_milli;
        state.debuff_until_battle = battle_id + outcome.debuff_cycles;
    }
}

std::vector<BrechaState> load_brecha_states(db::Database& db) {
    std::vector<BrechaState> out;
    auto q = db.prepare(
        "SELECT brecha_id, region_id, category_id, owner_side, owned_since_battle, grace_until_battle,"
        " debuff_value_milli, debuff_until_battle FROM brecha ORDER BY brecha_id");
    while (q.step()) {
        BrechaState s;
        s.brecha_id = static_cast<std::uint32_t>(q.column_int(0));
        s.region_id = static_cast<std::uint32_t>(q.column_int(1));
        s.category_id = static_cast<std::uint16_t>(q.column_int(2));
        s.owner = as_faction(q.column_int(3));
        s.owned_since_battle = static_cast<std::uint32_t>(q.column_int(4));
        s.grace_until_battle = static_cast<std::uint32_t>(q.column_int(5));
        s.debuff_milli = q.column_int(6);
        s.debuff_until_battle = static_cast<std::uint32_t>(q.column_int(7));
        out.push_back(s);
    }
    return out;
}

void save_brecha_state(db::Database& db, const BrechaState& s) {
    db.prepare(
          "INSERT OR REPLACE INTO brecha (brecha_id, region_id, category_id, owner_side, owned_since_battle,"
          " grace_until_battle, debuff_value_milli, debuff_until_battle) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8)")
        .bind(1, s.brecha_id)
        .bind(2, s.region_id)
        .bind(3, static_cast<int>(s.category_id))
        .bind(4, as_int(s.owner))
        .bind(5, s.owned_since_battle)
        .bind(6, s.grace_until_battle)
        .bind(7, s.debuff_milli)
        .bind(8, s.debuff_until_battle)
        .run();
}

void write_snapshot(db::Database& db, const BattleInput& in) {
    db.prepare("DELETE FROM battle_snapshot_participant WHERE battle_id = ?1").bind(1, in.battle_id).run();
    db.prepare("DELETE FROM battle_snapshot_brecha WHERE battle_id = ?1").bind(1, in.battle_id).run();
    auto p = db.prepare(
        "INSERT INTO battle_snapshot_participant (battle_id, character_guid, brecha_id, side, druid_mode, level,"
        " class_id, race_id, power, supplies_bonus_milli, eligible_rewards) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11)");
    for (const auto& x : in.participants) {
        p.reset();
        p.bind(1, in.battle_id)
            .bind(2, as_int(x.guid))
            .bind(3, x.brecha_id)
            .bind(4, static_cast<int>(x.side))
            .bind(5, static_cast<int>(x.mode))
            .bind(6, static_cast<int>(x.level))
            .bind(7, static_cast<int>(x.class_id))
            .bind(8, static_cast<int>(x.race_id))
            .bind(9, x.power)
            .bind(10, x.supply_bonus_milli)
            .bind(11, x.eligible ? 1 : 0)
            .run();
    }
    auto b = db.prepare(
        "INSERT INTO battle_snapshot_brecha (battle_id, brecha_id, owner_side, category_id, fortification, debuff_milli,"
        " seed, loot_table_win, loot_table_loss) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9)");
    for (const auto& x : in.brechas) {
        b.reset();
        b.bind(1, in.battle_id)
            .bind(2, x.brecha_id)
            .bind(3, as_int(x.owner))
            .bind(4, static_cast<int>(x.category_id))
            .bind(5, x.fortification)
            .bind(6, x.debuff_milli)
            .bind(7, as_int(x.seed))
            .bind(8, x.loot_table_win)
            .bind(9, x.loot_table_loss)
            .run();
    }
}

std::optional<BattleInput> load_snapshot(db::Database& db, std::uint32_t battle_id) {
    BattleInput in;
    in.battle_id = battle_id;
    auto b = db.prepare(
        "SELECT brecha_id, owner_side, category_id, fortification, debuff_milli, seed, loot_table_win, loot_table_loss"
        " FROM battle_snapshot_brecha WHERE battle_id = ?1 ORDER BY brecha_id");
    b.bind(1, battle_id);
    while (b.step()) {
        BrechaInput x;
        x.brecha_id = static_cast<std::uint32_t>(b.column_int(0));
        x.owner = as_faction(b.column_int(1));
        x.category_id = static_cast<std::uint16_t>(b.column_int(2));
        x.fortification = b.column_int(3);
        x.debuff_milli = b.column_int(4);
        x.seed = static_cast<std::uint64_t>(b.column_int(5));
        x.loot_table_win = static_cast<std::uint32_t>(b.column_int(6));
        x.loot_table_loss = static_cast<std::uint32_t>(b.column_int(7));
        in.brechas.push_back(x);
    }
    if (in.brechas.empty()) return std::nullopt;
    auto p = db.prepare(
        "SELECT character_guid, brecha_id, side, druid_mode, level, class_id, race_id, power, supplies_bonus_milli,"
        " eligible_rewards FROM battle_snapshot_participant WHERE battle_id = ?1 ORDER BY character_guid");
    p.bind(1, battle_id);
    while (p.step()) {
        ParticipantInput x;
        x.guid = static_cast<std::uint64_t>(p.column_int(0));
        x.brecha_id = static_cast<std::uint32_t>(p.column_int(1));
        x.side = static_cast<Side>(p.column_int(2));
        x.mode = static_cast<DruidMode>(p.column_int(3));
        x.level = static_cast<std::uint8_t>(p.column_int(4));
        x.class_id = static_cast<std::uint8_t>(p.column_int(5));
        x.race_id = static_cast<std::uint8_t>(p.column_int(6));
        x.power = p.column_int(7);
        x.supply_bonus_milli = p.column_int(8);
        x.eligible = p.column_int(9) != 0;
        in.participants.push_back(x);
    }
    return in;
}

void write_output(db::Database& db, std::uint32_t battle_id, const BattleOutput& out) {
    auto b = db.prepare(
        "INSERT INTO battle_result (battle_id, brecha_id, attackers, defenders, attack_raw, defense_raw, roll_attack,"
        " roll_defense, attack_final, defense_final, old_owner, new_owner, debuff_set_milli, debuff_cycles)"
        " VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14)");
    for (const auto& r : out.brechas) {
        b.reset();
        b.bind(1, battle_id)
            .bind(2, r.brecha_id)
            .bind(3, r.attackers)
            .bind(4, r.defenders)
            .bind(5, r.attack_raw)
            .bind(6, r.defense_raw)
            .bind(7, r.roll_attack)
            .bind(8, r.roll_defense)
            .bind(9, r.attack_final)
            .bind(10, r.defense_final)
            .bind(11, as_int(r.old_owner))
            .bind(12, as_int(r.new_owner))
            .bind(13, r.debuff_set_milli)
            .bind(14, r.debuff_cycles)
            .run();
    }
    auto p = db.prepare(
        "INSERT INTO battle_participant_result (battle_id, character_guid, brecha_id, side, contested, won, fallen,"
        " eligible, level, xp_milli, honor, loot_table, loot_seed, consume_supplies)"
        " VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14)");
    for (const auto& o : out.participants) {
        p.reset();
        p.bind(1, battle_id)
            .bind(2, as_int(o.guid))
            .bind(3, o.brecha_id)
            .bind(4, static_cast<int>(o.side))
            .bind(5, o.contested ? 1 : 0)
            .bind(6, o.won ? 1 : 0)
            .bind(7, o.fallen ? 1 : 0)
            .bind(8, o.eligible ? 1 : 0)
            .bind(9, static_cast<int>(o.level))
            .bind(10, o.xp_milli)
            .bind(11, o.honor)
            .bind(12, o.loot_table)
            .bind(13, as_int(o.loot_seed))
            .bind(14, o.consume_supplies ? 1 : 0)
            .run();
    }
}

std::optional<BattleOutput> load_output(db::Database& db, std::uint32_t battle_id) {
    BattleOutput out;
    auto b = db.prepare(
        "SELECT brecha_id, attackers, defenders, attack_raw, defense_raw, roll_attack, roll_defense, attack_final,"
        " defense_final, old_owner, new_owner, debuff_set_milli, debuff_cycles FROM battle_result"
        " WHERE battle_id = ?1 ORDER BY brecha_id");
    b.bind(1, battle_id);
    while (b.step()) {
        BrechaOutcome r;
        r.brecha_id = static_cast<std::uint32_t>(b.column_int(0));
        r.attackers = static_cast<std::uint32_t>(b.column_int(1));
        r.defenders = static_cast<std::uint32_t>(b.column_int(2));
        r.attack_raw = b.column_int(3);
        r.defense_raw = b.column_int(4);
        r.roll_attack = static_cast<std::int32_t>(b.column_int(5));
        r.roll_defense = static_cast<std::int32_t>(b.column_int(6));
        r.attack_final = b.column_int(7);
        r.defense_final = b.column_int(8);
        r.old_owner = as_faction(b.column_int(9));
        r.new_owner = as_faction(b.column_int(10));
        r.flipped = r.old_owner != r.new_owner;
        r.debuff_set_milli = b.column_int(11);
        r.debuff_cycles = static_cast<std::uint32_t>(b.column_int(12));
        out.brechas.push_back(r);
    }
    if (out.brechas.empty()) return std::nullopt;
    // Same order as resolve_battle: by Brecha, attackers first, then by guid.
    auto p = db.prepare(
        "SELECT character_guid, brecha_id, side, contested, won, fallen, eligible, level, xp_milli, honor, loot_table,"
        " loot_seed, consume_supplies FROM battle_participant_result WHERE battle_id = ?1"
        " ORDER BY brecha_id, side, character_guid");
    p.bind(1, battle_id);
    while (p.step()) {
        ParticipantOutcome o;
        o.guid = static_cast<std::uint64_t>(p.column_int(0));
        o.brecha_id = static_cast<std::uint32_t>(p.column_int(1));
        o.side = static_cast<Side>(p.column_int(2));
        o.contested = p.column_int(3) != 0;
        o.won = p.column_int(4) != 0;
        o.fallen = p.column_int(5) != 0;
        o.eligible = p.column_int(6) != 0;
        o.level = static_cast<std::uint8_t>(p.column_int(7));
        o.xp_milli = p.column_int(8);
        o.honor = static_cast<std::uint32_t>(p.column_int(9));
        o.loot_table = static_cast<std::uint32_t>(p.column_int(10));
        o.loot_seed = static_cast<std::uint64_t>(p.column_int(11));
        o.consume_supplies = p.column_int(12) != 0;
        out.participants.push_back(o);
    }
    return out;
}

std::int64_t stored_online_seconds(db::Database& db, std::uint64_t guid, std::int64_t from, std::int64_t to) {
    auto q = db.prepare(
        "SELECT started_at, ended_at FROM breach_presence WHERE character_guid = ?1 AND ended_at > ?2 AND started_at < ?3");
    q.bind(1, as_int(guid)).bind(2, from).bind(3, to);
    std::int64_t total = 0;
    while (q.step()) total += std::min(to, q.column_int(1)) - std::max(from, q.column_int(0));
    return total;
}

}  // namespace tf::breaches
