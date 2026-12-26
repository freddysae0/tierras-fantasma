#include "game/systems/s18_breaches/honor.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s04_experience.hpp"
#include "game/core/contracts/s15_social.hpp"
#include "game/core/game_events.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <cmath>
#include <memory>
#include <set>

namespace tf::breaches {

namespace {

constexpr std::int64_t kDay = 86400;

// Gray level when 04 is not installed: the classic rule of thumb.
std::uint8_t fallback_gray_level(std::uint8_t level) {
    if (level <= 5) return 0;
    if (level < 40) return static_cast<std::uint8_t>(level - 5 - level / 10);
    return static_cast<std::uint8_t>(level - 1 - level / 5);
}

std::int64_t as_int(ObjectGuid g) { return static_cast<std::int64_t>(g.raw); }

}  // namespace

// ------------------------------------------------------------ KillLedger ---

void KillLedger::forget_older_than(std::int64_t limit) {
    while (!records_.empty() && records_.front().at <= limit) records_.pop_front();
}

KillVerdict KillLedger::record(const HonorData& rules, std::uint64_t killer, std::uint64_t victim, std::int64_t now) {
    forget_older_than(now - kDay);
    KillVerdict v;
    std::set<std::uint64_t> rewarded_victims;
    for (const auto& r : records_) {
        if ((r.killer == killer && r.victim == victim) || (r.killer == victim && r.victim == killer)) ++v.pair_kills;
        if (r.killer == killer && r.victim == victim) ++v.dr_step;
        if (r.killer == killer && r.percent > 0) rewarded_victims.insert(r.victim);
    }
    ++v.pair_kills;  // this one

    const auto& steps = rules.dr_steps;
    v.percent = steps[std::min<std::size_t>(v.dr_step, steps.size() - 1)];
    if (!rewarded_victims.contains(victim) && rewarded_victims.size() >= rules.daily_victims_cap) v.percent = 0;  // R43
    if (v.pair_kills > rules.kill_trade_threshold) {  // R44
        v.trade_blocked = true;
        v.trade_alert = v.pair_kills == rules.kill_trade_threshold + 1;
        v.percent = 0;
    }
    records_.push_back({killer, victim, now, v.percent});
    return v;
}

std::uint32_t KillLedger::kills_today(std::uint64_t killer, std::int64_t now) const {
    return static_cast<std::uint32_t>(std::count_if(records_.begin(), records_.end(),
                                                    [&](const Record& r) { return r.killer == killer && r.at > now - kDay; }));
}

// ---------------------------------------------------------- HonorService ---

HonorService::HonorService(World& world, const BreachContent& content, std::function<std::int64_t()> clock)
    : world_(world), content_(content), clock_(std::move(clock)) {}

std::uint32_t HonorService::honor(const Player& player) const {
    const auto* s = player.get<PvpState>();
    return s ? s->honor_total : 0;
}

std::uint32_t HonorService::season_honor(const Player& player) const {
    const auto* s = player.get<PvpState>();
    return s ? s->honor_season : 0;
}

std::uint32_t HonorService::honorable_kills(const Player& player) const {
    const auto* s = player.get<PvpState>();
    return s ? s->honorable_kills_total : 0;
}

void HonorService::add_honor(Player& player, std::uint32_t amount) { give(player, amount, HonorReason::other); }

void HonorService::give(Player& player, std::uint32_t amount, HonorReason reason, const std::string& victim_name,
                        std::uint32_t dr_percent) {
    auto& s = player.get_or_add<PvpState>();
    s.honor_total += amount;
    s.honor_season += amount;
    if (amount > 0) {
        metrics().increment(std::string("honor_awarded_total.") +
                                (reason == HonorReason::battle ? "battle" : reason == HonorReason::kill ? "kill" : "other"),
                            amount);
    }
    persist(player);
    send_update(player, static_cast<std::int32_t>(amount), reason, victim_name, dr_percent);
}

void HonorService::send_update(Player& player, std::int32_t delta, HonorReason reason, const std::string& victim_name,
                               std::uint32_t dr_percent) {
    const auto& s = player.get_or_add<PvpState>();
    ByteBuffer b;
    b.write_u32(s.honor_total);
    b.write_u32(s.honor_season);
    b.write_u32(s.honorable_kills_total);
    b.write_u32(ledger_.kills_today(player.guid().raw, clock_()));
    b.write_i32(delta);
    b.write_u8(static_cast<std::uint8_t>(reason));
    b.write_string(victim_name);
    b.write_u8(static_cast<std::uint8_t>(dr_percent));
    world_.send_to(player, {Opcode::SMSG_HONOR_UPDATE, std::move(b)});
}

void HonorService::persist(const Player& player) {
    const auto* s = player.get<PvpState>();
    if (!s) return;
    const PvpState copy = *s;
    const auto guid = as_int(player.guid());
    world_.characters_db().post([copy, guid](db::Database& db) {
        db.prepare(
              "INSERT INTO character_pvp (character_guid, honor_total, honor_season, honorable_kills_total,"
              " dishonorable_kills_total, show_in_chronicle) VALUES (?1, ?2, ?3, ?4, ?5, ?6)"
              " ON CONFLICT(character_guid) DO UPDATE SET honor_total = ?2, honor_season = ?3,"
              " honorable_kills_total = ?4, dishonorable_kills_total = ?5, show_in_chronicle = ?6")
            .bind(1, guid)
            .bind(2, copy.honor_total)
            .bind(3, copy.honor_season)
            .bind(4, copy.honorable_kills_total)
            .bind(5, copy.dishonorable_kills_total)
            .bind(6, copy.show_in_chronicle ? 1 : 0)
            .run();
    });
}

void HonorService::set_chronicle_opt_in(Player& player, bool enabled) {
    const std::uint64_t now = world_.now_ms();
    auto& last = last_opt_in_ms_[player.guid().raw];
    if (last != 0 && now - last < 10'000) return send_chronicle_opt_in(player);  // 1 every 10 s
    last = now == 0 ? 1 : now;
    player.get_or_add<PvpState>().show_in_chronicle = enabled;
    persist(player);
    send_chronicle_opt_in(player);
    send_update(player, 0, HonorReason::none, {}, 0);
}

// What is kept, which may not be what was asked for: the client shows it as a check box.
void HonorService::send_chronicle_opt_in(const Player& player) {
    const auto* state = player.get<PvpState>();
    ByteBuffer b;
    b.write_u8(state && state->show_in_chronicle ? 1 : 0);
    world_.send_to(player, {Opcode::SMSG_CHRONICLE_OPT_IN, std::move(b)});
}

void HonorService::on_player_resurrected(ObjectGuid player) { resurrected_at_[player.raw] = clock_(); }

void HonorService::on_player_died(ObjectGuid victim_guid, ObjectGuid killer_guid) {
    if (killer_guid.type() != GuidType::player || killer_guid == victim_guid) return;
    Player* victim = world_.find_player(victim_guid);
    Player* killer = world_.find_player(killer_guid);
    if (!victim || !killer) return;
    if (killer->faction == Faction::none || killer->faction == victim->faction) return;

    // R39: gray victims give nothing.
    const auto* experience = world_.services().get<IExperience>();
    const std::uint8_t gray = experience ? experience->gray_level(killer->level) : fallback_gray_level(killer->level);
    if (victim->level <= gray) return;
    // R41: just resurrected.
    const std::int64_t now = clock_();
    if (auto it = resurrected_at_.find(victim_guid.raw); it != resurrected_at_.end() && now - it->second < content_.honor.res_grace_s) {
        return;
    }

    const auto& rules = content_.honor;
    const KillVerdict verdict = ledger_.record(rules, killer_guid.raw, victim_guid.raw, now);
    if (verdict.trade_alert) {
        metrics().increment("pvp_kill_trade_suspected_total");
        log::warn("pvp.kill_trade_suspected", {{"pair_kills_24h", verdict.pair_kills}});
        world_.events().publish(PvpKillTradeSuspected{killer_guid, victim_guid, verdict.pair_kills});
    }

    // Share among the killer's group members near the victim (R39).
    std::vector<Player*> recipients{killer};
    if (const auto* social = world_.services().get<ISocial>()) {
        if (const std::uint32_t group = social->group_id(*killer); group != 0) {
            for (ObjectGuid member : social->group_members(group)) {
                Player* p = world_.find_player(member);
                if (!p || p == killer || p->faction != killer->faction || p->position.map_id != victim->position.map_id) continue;
                const float dist = std::hypot(p->position.x - victim->position.x, p->position.y - victim->position.y);
                if (dist <= rules.group_range_tiles) recipients.push_back(p);
            }
        }
    }
    const std::uint32_t total = rules.kill_base * verdict.percent / 100;
    const std::uint32_t share = total / static_cast<std::uint32_t>(recipients.size());

    killer->get_or_add<PvpState>().honorable_kills_total += 1;
    for (Player* p : recipients) give(*p, share, HonorReason::kill, victim->name, verdict.percent);

    log::info("pvp.honorable_kill", {{"dr_step", verdict.dr_step},
                                     {"level_diff", static_cast<int>(killer->level) - static_cast<int>(victim->level)},
                                     {"group_size", recipients.size()},
                                     {"trade_blocked", verdict.trade_blocked}});
    world_.events().publish(HonorableKill{killer_guid, victim_guid, total});

    const auto killer_id = as_int(killer_guid), victim_id = as_int(victim_guid);
    const std::uint32_t dr = verdict.dr_step;
    world_.characters_db().post([killer_id, victim_id, now, total, dr](db::Database& db) {
        db.prepare("INSERT INTO pvp_kill_log (killer_guid, victim_guid, killed_at, honor_awarded, dr_step) VALUES (?1, ?2, ?3, ?4, ?5)")
            .bind(1, killer_id)
            .bind(2, victim_id)
            .bind(3, now)
            .bind(4, total)
            .bind(5, dr)
            .run();
    });
}

void HonorService::on_creature_killed(ObjectGuid creature_guid, std::uint32_t entry, ObjectGuid killer_guid) {
    const auto& civilians = content_.honor.civilian_creature_entries;
    if (std::find(civilians.begin(), civilians.end(), entry) == civilians.end()) return;
    Player* killer = world_.find_player(killer_guid);
    Creature* creature = world_.find_creature(creature_guid);
    if (!killer || !creature) return;
    if (creature->faction == Faction::none || creature->faction == killer->faction) return;

    // R42: dishonorable kill, takes season honor away.
    auto& s = killer->get_or_add<PvpState>();
    const std::uint32_t penalty = std::min(content_.honor.dishonor_penalty, s.honor_season);
    s.honor_season -= penalty;
    s.dishonorable_kills_total += 1;
    metrics().increment("dishonorable_kills_total");
    persist(*killer);
    send_update(*killer, -static_cast<std::int32_t>(penalty), HonorReason::dishonor, {}, 0);
}

void HonorService::load_recent_kills() {
    const std::int64_t now = clock_();
    auto rows = std::make_shared<std::vector<KillLedger::Record>>();
    world_.characters_db().post(
        [rows, now](db::Database& db) {
            db.prepare("DELETE FROM pvp_kill_log WHERE killed_at < ?1").bind(1, now - 7 * kDay).run();
            auto q = db.prepare(
                "SELECT killer_guid, victim_guid, killed_at, honor_awarded FROM pvp_kill_log WHERE killed_at > ?1 ORDER BY killed_at, id");
            q.bind(1, now - kDay);
            while (q.step()) {
                rows->push_back({static_cast<std::uint64_t>(q.column_int(0)), static_cast<std::uint64_t>(q.column_int(1)),
                                 q.column_int(2), static_cast<std::uint32_t>(q.column_int(3) > 0 ? 1 : 0)});
            }
        },
        [this, rows] {
            for (const auto& r : *rows) ledger_.add(r);
        });
}

}  // namespace tf::breaches
