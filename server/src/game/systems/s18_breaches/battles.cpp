#include "game/systems/s18_breaches/battles.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s04_experience.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/core/contracts/s12_loot.hpp"
#include "game/core/contracts/s14_chat.hpp"
#include "game/core/contracts/s17_zones.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s18_breaches/chronicle.hpp"
#include "game/systems/s18_breaches/rng.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <chrono>
#include <cmath>

namespace tf::breaches {

namespace {

constexpr std::int64_t kDay = 86400;
constexpr std::size_t kMaxSupplies = 8;

// Values of the BattleChoiceResult enum (shared/protocol/opcodes/18-breaches.json).
using R = BattleChoiceResult;

std::int64_t as_int(std::uint64_t v) { return static_cast<std::int64_t>(v); }

}  // namespace

struct BreachBattles::ResolveResult {
    std::uint32_t battle_id = 0;
    bool ok = false;
    BattleOutput output;
    std::int64_t duration_ms = 0;
};

BreachBattles::BreachBattles(World& world, std::shared_ptr<const BreachContent> content, BattleSettings settings,
                             std::shared_ptr<HonorService> honor, std::function<std::int64_t()> clock)
    : world_(world),
      content_(std::move(content)),
      settings_(std::move(settings)),
      schedule_(settings_.schedule),
      honor_(std::move(honor)),
      clock_(std::move(clock)) {}

// ------------------------------------------------------------- startup ---

void BreachBattles::load(db::Database& db) {
    for (auto s : load_brecha_states(db)) {
        // Where it stands is content, not something that happened: the map can change.
        if (const auto it = content_->brechas.find(s.brecha_id); it != content_->brechas.end()) s.region_id = it->second.region_id;
        brechas_[s.brecha_id] = s;
    }
    for (const auto& [id, data] : content_->brechas) {
        if (brechas_.contains(id)) continue;
        BrechaState s;
        s.brecha_id = id;
        s.region_id = data.region_id;
        s.category_id = data.category_id;
        s.owner = data.initial_owner;
        save_brecha_state(db, s);
        brechas_[id] = s;
    }

    auto max_id = db.prepare("SELECT COALESCE(MAX(battle_id), 0) FROM battle_cycle");
    if (max_id.step()) max_battle_id_ = static_cast<std::uint32_t>(max_id.column_int(0));
    auto published = db.prepare("SELECT COALESCE(MAX(battle_id), 0) FROM battle_cycle WHERE status = 'published'");
    if (published.step()) last_published_ = static_cast<std::uint32_t>(published.column_int(0));
    if (last_published_ != 0) {
        if (auto out = load_output(db, last_published_)) last_summary_ = out->brechas;
    }

    auto current = db.prepare(
        "SELECT battle_id, bell_at, status FROM battle_cycle WHERE status IN ('open', 'locked') ORDER BY battle_id DESC LIMIT 1");
    if (!current.step()) return;
    cycle_.battle_id = static_cast<std::uint32_t>(current.column_int(0));
    cycle_.bell_at = current.column_int(1);
    cycle_.status = current.column_text(2) == "locked" ? CycleStatus::locked : CycleStatus::open;

    auto choices = db.prepare(
        "SELECT character_guid, account_id, brecha_id, side, druid_mode, faction, level, class_id, race_id, power, chosen_at"
        " FROM battle_choice WHERE battle_id = ?1");
    choices.bind(1, cycle_.battle_id);
    while (choices.step()) {
        Choice c;
        c.guid = static_cast<std::uint64_t>(choices.column_int(0));
        c.account_id = static_cast<std::uint32_t>(choices.column_int(1));
        c.brecha_id = static_cast<std::uint32_t>(choices.column_int(2));
        c.side = static_cast<Side>(choices.column_int(3));
        c.mode = static_cast<DruidMode>(choices.column_int(4));
        c.faction = static_cast<Faction>(choices.column_int(5));
        c.level = static_cast<std::uint8_t>(choices.column_int(6));
        c.class_id = static_cast<std::uint8_t>(choices.column_int(7));
        c.race_id = static_cast<std::uint8_t>(choices.column_int(8));
        c.power = choices.column_int(9);
        c.chosen_at = choices.column_int(10);
        choices_[c.guid] = c;
    }
    auto supplies = db.prepare("SELECT character_guid, item_id FROM battle_supply WHERE battle_id = ?1 AND status = 'locked'");
    supplies.bind(1, cycle_.battle_id);
    while (supplies.step()) {
        auto it = choices_.find(static_cast<std::uint64_t>(supplies.column_int(0)));
        if (it != choices_.end()) it->second.supplies.push_back(static_cast<std::uint32_t>(supplies.column_int(1)));
    }
}

void BreachBattles::register_handlers() {
    auto& ops = world_.opcodes();
    ops.add(Opcode::CMSG_BATTLE_STATE_QUERY, SessionState::in_world, [this](Session& s, Packet& p) { handle_state_query(s, p); });
    ops.add(Opcode::CMSG_BATTLE_CHOOSE, SessionState::in_world, [this](Session& s, Packet& p) { handle_choose(s, p); });
    ops.add(Opcode::CMSG_BATTLE_CANCEL_CHOICE, SessionState::in_world, [this](Session& s, Packet& p) { handle_cancel(s, p); });
    ops.add(Opcode::CMSG_BATTLE_CHRONICLE, SessionState::in_world, [this](Session& s, Packet& p) { handle_chronicle(s, p); });
    ops.add(Opcode::CMSG_SET_CHRONICLE_OPT_IN, SessionState::in_world, [this](Session& s, Packet& p) { handle_opt_in(s, p); });
}

// --------------------------------------------------------------- cycle ---

void BreachBattles::update() {
    const std::int64_t t = now();
    if (!started_) {
        started_ = true;
        honor_->load_recent_kills();
        if (cycle_.battle_id == 0) {
            start_cycle(t);
        } else {
            for (int w : settings_.warning_minutes) {
                if (t >= cycle_.bell_at - w * 60) cycle_.warnings_sent.insert(w);
            }
        }
    }
    track_presence(t);
    if (cycle_.status == CycleStatus::open) {
        send_warnings(t);
        if (t >= cycle_.bell_at - settings_.lock_seconds) lock_cycle(t);
    }
    if (cycle_.status == CycleStatus::locked) {
        send_warnings(t);
        if (t >= cycle_.bell_at) resolve_cycle(t);
    }
    if (cycle_.status == CycleStatus::published) start_cycle(t);
}

std::uint64_t BreachBattles::world_seed() const {
    if (settings_.world_seed != 0) return settings_.world_seed;
    const auto* terrain = world_.services().get<ITerrain>();
    return terrain ? terrain->seed(0) : 0;
}

void BreachBattles::start_cycle(std::int64_t t) {
    cycle_ = {};
    cycle_.battle_id = ++max_battle_id_;
    cycle_.bell_at = schedule_.next_bell_after(t);
    cycle_.status = CycleStatus::open;
    for (int w : settings_.warning_minutes) {
        if (t >= cycle_.bell_at - w * 60) cycle_.warnings_sent.insert(w);  // too late for this one
    }
    choices_.clear();
    const auto id = cycle_.battle_id;
    const auto bell = cycle_.bell_at;
    const auto version = content_->formula.version;
    const auto seed = as_int(world_seed());
    world_.characters_db().post([id, bell, version, seed](db::Database& db) {
        db.prepare(
              "INSERT OR IGNORE INTO battle_cycle (battle_id, bell_at, status, formula_version, rng_version, world_seed)"
              " VALUES (?1, ?2, 'open', ?3, ?4, ?5)")
            .bind(1, id)
            .bind(2, bell)
            .bind(3, static_cast<int>(version))
            .bind(4, static_cast<int>(kRngVersion))
            .bind(5, seed)
            .run();
    });
    log::info("battle.cycle_opened", {{"battle_id", id}, {"bell_at", bell}});
}

void BreachBattles::send_warnings(std::int64_t t) {
    for (int w : settings_.warning_minutes) {
        if (cycle_.warnings_sent.contains(w) || t < cycle_.bell_at - w * 60 || t >= cycle_.bell_at) continue;
        cycle_.warnings_sent.insert(w);
        world_.for_each_player([&](Player& p) {
            ByteBuffer b;
            b.write_u8(static_cast<std::uint8_t>(w));
            world_.send_to(p, {Opcode::SMSG_BATTLE_BELL_WARNING, std::move(b)});
        });
        if (auto* chat = world_.services().get<IChat>()) {
            std::uint64_t state = 0;
            const std::string phrase = pick_phrase(content_->chronicle, "bell_warning", Faction::none, state);
            if (!phrase.empty()) chat->broadcast_system(fill_template(phrase, {{"minutos", std::to_string(w)}}));
        }
    }
}

void BreachBattles::lock_cycle(std::int64_t t) {
    // The state changes here, on the world thread, before anything else: a
    // choice handled after this line (even in the same tick) gets `locked`.
    cycle_.status = CycleStatus::locked;
    const auto& f = content_->formula;

    BattleInput input;
    input.battle_id = cycle_.battle_id;
    const auto* inventory = world_.services().get<IInventory>();
    for (auto& [guid, choice] : choices_) {
        if (Player* p = world_.find_player(ObjectGuid{guid})) {  // online: read the server's current values
            choice.level = p->level;
            const auto ilvl = inventory ? std::llround(inventory->average_item_level(*p)) : 0;
            choice.power = participant_power(f.constants, p->level, ilvl);
        }
        ParticipantInput x;
        x.guid = guid;
        x.brecha_id = choice.brecha_id;
        x.side = choice.side;
        x.mode = choice.mode;
        x.level = choice.level;
        x.class_id = choice.class_id;
        x.race_id = choice.race_id;
        x.power = choice.power;
        for (std::uint32_t item : choice.supplies) {
            if (auto it = content_->supplies.find(item); it != content_->supplies.end()) x.supply_bonus_milli += it->second.bonus_milli;
        }
        input.participants.push_back(x);
    }
    const std::uint64_t seed = world_seed();
    for (const auto& [id, state] : brechas_) {
        const auto& category = content_->categories.at(state.category_id);
        BrechaInput b;
        b.brecha_id = id;
        b.owner = state.owner;
        b.category_id = state.category_id;
        b.fortification = category.base_fortification * 1000;
        if (input.battle_id <= state.grace_until_battle) {
            b.fortification = b.fortification * (1000 + f.constants.grace_fortification_milli) / 1000;
        }
        b.debuff_milli = input.battle_id <= state.debuff_until_battle ? state.debuff_milli : 0;
        b.seed = mix_seed(seed, input.battle_id, id);
        b.loot_table_win = category.loot_table_win;
        b.loot_table_loss = category.loot_table_loss;
        input.brechas.push_back(b);
    }

    // Eligibility (R30) needs the stored presence; the job adds the open sessions.
    const auto open_sessions = online_since_;
    const std::int64_t window_start = cycle_.bell_at - kDay;
    const std::int64_t min_online = settings_.min_online_seconds;
    auto counts = std::make_shared<std::pair<std::size_t, std::size_t>>(input.participants.size(), 0);
    world_.characters_db().post(
        [input, open_sessions, window_start, min_online, t, counts](db::Database& db) mutable {
            for (auto& p : input.participants) {
                std::int64_t seconds = stored_online_seconds(db, p.guid, window_start, t);
                if (auto it = open_sessions.find(p.guid); it != open_sessions.end()) {
                    seconds += t - std::max(window_start, it->second);
                }
                p.eligible = seconds >= min_online;
                if (p.eligible) ++counts->second;
            }
            db::Transaction tx(db);
            write_snapshot(db, input);
            db.prepare("UPDATE battle_cycle SET status = 'locked', locked_at = ?2 WHERE battle_id = ?1")
                .bind(1, input.battle_id)
                .bind(2, t)
                .run();
            tx.commit();
        },
        [id = input.battle_id, counts, brechas = input.brechas.size()] {
            log::info("battle.locked", {{"battle_id", id}, {"participants", counts->first}, {"eligible", counts->second},
                                        {"brechas", brechas}});
        });
}

void BreachBattles::resolve_cycle(std::int64_t t) {
    cycle_.status = CycleStatus::resolving;
    const std::uint32_t id = cycle_.battle_id;
    auto content = content_;
    ChronicleInput chronicle;
    chronicle.bell_hhmm = schedule_.local_hhmm(cycle_.bell_at);
    for (const auto& [bid, data] : content_->brechas) chronicle.names[bid] = data.name;
    chronicle.seed = mix_seed(world_seed(), id, 0);
    auto result = std::make_shared<ResolveResult>();
    result->battle_id = id;

    world_.characters_db().post(
        [content, chronicle, id, t, result](db::Database& db) mutable {
            const auto started = std::chrono::steady_clock::now();
            // Idempotent (R18): if this battle was already written, reuse it.
            if (auto existing = load_output(db, id)) {
                result->output = std::move(*existing);
                result->ok = true;
                return;
            }
            auto input = load_snapshot(db, id);
            if (!input) return;
            result->output = resolve_battle(*input, content->formula);

            auto names = db.prepare(
                "SELECT c.name FROM battle_snapshot_participant s"
                " JOIN character_pvp p ON p.character_guid = s.character_guid"
                " JOIN characters c ON c.guid = (s.character_guid & 72057594037927935)"
                " WHERE s.battle_id = ?1 AND p.show_in_chronicle = 1 ORDER BY c.name LIMIT 5");
            names.bind(1, id);
            while (names.step()) chronicle.opted_in_names.push_back(names.column_text(0));
            const std::string text = write_chronicle(content->chronicle, result->output, chronicle);

            db::Transaction tx(db);
            write_output(db, id, result->output);
            auto supplies = db.prepare(
                "UPDATE battle_supply SET status = ?3 WHERE battle_id = ?1 AND character_guid = ?2 AND status = 'locked'");
            for (const auto& o : result->output.participants) {
                supplies.reset();
                supplies.bind(1, id).bind(2, as_int(o.guid)).bind(3, o.consume_supplies ? "consumed" : "to_return").run();
            }
            auto states = load_brecha_states(db);
            for (auto& s : states) {
                for (const auto& o : result->output.brechas) {
                    if (o.brecha_id == s.brecha_id) apply_outcome(s, o, id);
                }
                save_brecha_state(db, s);
            }
            db.prepare("INSERT OR REPLACE INTO battle_chronicle (battle_id, generator, generator_version, text, created_at)"
                       " VALUES (?1, 'template', ?2, ?3, ?4)")
                .bind(1, id)
                .bind(2, static_cast<int>(kChronicleTemplateVersion))
                .bind(3, text)
                .bind(4, t)
                .run();
            result->duration_ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count();
            db.prepare("UPDATE battle_cycle SET status = 'published', resolved_at = ?2, duration_ms = ?3 WHERE battle_id = ?1")
                .bind(1, id)
                .bind(2, t)
                .bind(3, result->duration_ms)
                .run();
            tx.commit();
            result->ok = true;
        },
        [this, result] { on_resolved(*result); });
}

void BreachBattles::on_resolved(const ResolveResult& result) {
    if (!result.ok) {
        log::error("battle.resolve_failed", {{"battle_id", result.battle_id}});
        metrics().increment("battle_resolve_failed_total");
        cycle_.status = CycleStatus::published;  // the next cycle starts; the snapshot stays for investigation
        return;
    }
    std::size_t flips = 0;
    for (const auto& o : result.output.brechas) {
        if (auto it = brechas_.find(o.brecha_id); it != brechas_.end()) apply_outcome(it->second, o, result.battle_id);
        if (o.flipped) {
            ++flips;
            metrics().increment(std::string("battle_flips_total.") + (o.new_owner == Faction::seal ? "seal" : "veil"));
        }
        if (o.attackers > 0) {
            const std::int64_t total = std::max<std::int64_t>(1, o.attack_final + o.defense_final);
            log::info("battle.brecha_result",
                      {{"battle_id", result.battle_id}, {"brecha_id", o.brecha_id}, {"attackers", o.attackers},
                       {"defenders", o.defenders}, {"attack_final", o.attack_final}, {"defense_final", o.defense_final},
                       {"margin_pct", (o.attack_final - o.defense_final) * 100 / total}, {"flipped", o.flipped}});
        }
    }
    log::info("battle.resolved", {{"battle_id", result.battle_id}, {"formula_version", content_->formula.version},
                                  {"rng_version", kRngVersion}, {"brechas", result.output.brechas.size()},
                                  {"flips", flips}, {"duration_ms", result.duration_ms}});

    last_published_ = result.battle_id;
    last_summary_ = result.output.brechas;
    cycle_.status = CycleStatus::published;

    // Summary for everyone online; participants get theirs with the personal part on delivery.
    std::unordered_set<std::uint64_t> participants;
    for (const auto& o : result.output.participants) participants.insert(o.guid);
    world_.for_each_player([&](Player& p) {
        if (participants.contains(p.guid().raw)) return;
        ByteBuffer b;
        b.write_u32(result.battle_id);
        b.write_u8(static_cast<std::uint8_t>(std::min<std::size_t>(255, last_summary_.size())));
        for (std::size_t i = 0; i < last_summary_.size() && i < 255; ++i) {
            const auto& o = last_summary_[i];
            b.write_u32(o.brecha_id);
            b.write_u8(static_cast<std::uint8_t>(o.old_owner));
            b.write_u8(static_cast<std::uint8_t>(o.new_owner));
            b.write_u8(estimate(o.attackers));
            b.write_u8(estimate(o.defenders));
        }
        b.write_u8(0);   // participated
        b.write_u32(0);  // brecha_id
        b.write_u8(0);   // won
        b.write_u8(0);   // fallen
        b.write_u32(0);  // xp
        b.write_u32(0);  // honor
        b.write_u8(0);   // items
        world_.send_to(p, {Opcode::SMSG_BATTLE_RESULT, std::move(b)});
    });
    world_.events().publish(BreachBattleResolved{result.battle_id});
    for (std::uint64_t guid : participants) {
        if (world_.find_player(ObjectGuid{guid})) deliver_pending(guid);
    }
}

// ------------------------------------------------------ presence, rewards ---

void BreachBattles::track_presence(std::int64_t t) {
    std::unordered_set<std::uint64_t> seen;
    world_.for_each_player([&](Player& p) {
        seen.insert(p.guid().raw);
        if (online_since_.emplace(p.guid().raw, t).second) deliver_pending(p.guid().raw);  // just arrived
    });
    for (auto it = online_since_.begin(); it != online_since_.end();) {
        if (seen.contains(it->first)) {
            ++it;
            continue;
        }
        const auto guid = as_int(it->first);
        const std::int64_t started = it->second;
        world_.characters_db().post([guid, started, t](db::Database& db) {
            db.prepare("INSERT INTO breach_presence (character_guid, started_at, ended_at) VALUES (?1, ?2, ?3)")
                .bind(1, guid)
                .bind(2, started)
                .bind(3, t)
                .run();
            db.prepare("DELETE FROM breach_presence WHERE ended_at < ?1").bind(1, t - 2 * kDay).run();
        });
        it = online_since_.erase(it);
    }
}

void BreachBattles::deliver_pending(std::uint64_t guid) {
    if (!delivering_.insert(guid).second) return;  // a query is already on its way
    struct Pending {
        std::uint32_t battle_id, brecha_id;
        bool won, fallen, eligible;
        std::uint8_t level;
        std::int64_t xp_milli;
        std::uint32_t honor, loot_table;
        std::uint64_t loot_seed;
    };
    struct Rows {
        std::vector<Pending> rewards;
        std::vector<std::pair<std::uint32_t, std::uint32_t>> supplies;  // battle_id, item_id
    };
    auto rows = std::make_shared<Rows>();
    world_.characters_db().post(
        [guid, rows](db::Database& db) {
            auto q = db.prepare(
                "SELECT battle_id, brecha_id, won, fallen, eligible, level, xp_milli, honor, loot_table, loot_seed"
                " FROM battle_participant_result WHERE character_guid = ?1 AND delivered = 0 ORDER BY battle_id");
            q.bind(1, as_int(guid));
            while (q.step()) {
                rows->rewards.push_back({static_cast<std::uint32_t>(q.column_int(0)), static_cast<std::uint32_t>(q.column_int(1)),
                                         q.column_int(2) != 0, q.column_int(3) != 0, q.column_int(4) != 0,
                                         static_cast<std::uint8_t>(q.column_int(5)), q.column_int(6),
                                         static_cast<std::uint32_t>(q.column_int(7)), static_cast<std::uint32_t>(q.column_int(8)),
                                         static_cast<std::uint64_t>(q.column_int(9))});
            }
            auto s = db.prepare("SELECT battle_id, item_id FROM battle_supply WHERE character_guid = ?1 AND status = 'to_return'");
            s.bind(1, as_int(guid));
            while (s.step()) {
                rows->supplies.emplace_back(static_cast<std::uint32_t>(s.column_int(0)), static_cast<std::uint32_t>(s.column_int(1)));
            }
        },
        [this, guid, rows] {
            delivering_.erase(guid);
            Player* player = world_.find_player(ObjectGuid{guid});
            if (!player) return;  // left meanwhile: next time
            auto* experience = world_.services().get<IExperience>();
            auto* loot = world_.services().get<ILoot>();
            for (const auto& r : rows->rewards) {
                std::uint32_t xp = 0;
                if (experience && r.xp_milli > 0) {
                    xp = static_cast<std::uint32_t>(experience->xp_for_next_level(r.level) * r.xp_milli / 1000);
                    if (xp > 0) xp = experience->grant_xp(*player, xp, XpSource::breach_battle, r.brecha_id);
                }
                if (r.honor > 0) honor_->give(*player, r.honor, HonorReason::battle);
                std::size_t items = 0;
                if (loot && r.loot_table != 0) {
                    auto drops = loot->roll(r.loot_table, r.loot_seed);
                    items = drops.size();
                    if (!drops.empty()) loot->grant(*player, drops, 0);
                }

                ByteBuffer b;
                b.write_u32(r.battle_id);
                const bool summary = r.battle_id == last_published_;
                const std::size_t n = summary ? std::min<std::size_t>(255, last_summary_.size()) : 0;
                b.write_u8(static_cast<std::uint8_t>(n));
                for (std::size_t i = 0; i < n; ++i) {
                    const auto& o = last_summary_[i];
                    b.write_u32(o.brecha_id);
                    b.write_u8(static_cast<std::uint8_t>(o.old_owner));
                    b.write_u8(static_cast<std::uint8_t>(o.new_owner));
                    b.write_u8(estimate(o.attackers));
                    b.write_u8(estimate(o.defenders));
                }
                b.write_u8(1);
                b.write_u32(r.brecha_id);
                b.write_u8(r.won ? 1 : 0);
                b.write_u8(r.fallen ? 1 : 0);
                b.write_u32(xp);
                b.write_u32(r.honor);
                b.write_u8(static_cast<std::uint8_t>(std::min<std::size_t>(255, items)));
                world_.send_to(*player, {Opcode::SMSG_BATTLE_RESULT, std::move(b)});

                const auto battle = r.battle_id;
                world_.characters_db().post([battle, guid, xp](db::Database& db) {
                    db.prepare("UPDATE battle_participant_result SET delivered = 1, xp = ?3"
                               " WHERE battle_id = ?1 AND character_guid = ?2 AND delivered = 0")
                        .bind(1, battle)
                        .bind(2, as_int(guid))
                        .bind(3, xp)
                        .run();
                });
            }
            if (!rows->supplies.empty()) {
                if (auto* inventory = world_.services().get<IInventory>()) {
                    for (const auto& [battle, item] : rows->supplies) {
                        inventory->add_item(*player, item, 1, true);
                        world_.characters_db().post([battle = battle, item = item, guid](db::Database& db) {
                            db.prepare("UPDATE battle_supply SET status = 'returned' WHERE battle_id = ?1 AND character_guid = ?2 AND item_id = ?3")
                                .bind(1, battle)
                                .bind(2, as_int(guid))
                                .bind(3, item)
                                .run();
                        });
                    }
                }
            }
        });
}

// ------------------------------------------------------------- choices ---

bool BreachBattles::can_attack(const BrechaState& brecha, Faction faction) const {
    if (faction == Faction::none || brecha.owner == faction) return false;
    const auto& data = content_->brechas.at(brecha.brecha_id);
    if (std::find(data.borders.begin(), data.borders.end(), faction) != data.borders.end()) return true;
    for (std::uint32_t neighbour : data.adjacent) {
        if (auto it = brechas_.find(neighbour); it != brechas_.end() && it->second.owner == faction) return true;
    }
    return false;
}

std::uint8_t BreachBattles::estimate(std::uint32_t count) const {
    if (count == 0) return static_cast<std::uint8_t>(BattleEstimate::BATTLE_ESTIMATE_NONE);
    if (count < content_->estimate_plenty_from) return static_cast<std::uint8_t>(BattleEstimate::BATTLE_ESTIMATE_FEW);
    if (count < content_->estimate_many_from) return static_cast<std::uint8_t>(BattleEstimate::BATTLE_ESTIMATE_PLENTY);
    return static_cast<std::uint8_t>(BattleEstimate::BATTLE_ESTIMATE_MANY);
}

const Choice* BreachBattles::choice_of(ObjectGuid player) const {
    auto it = choices_.find(player.raw);
    return it == choices_.end() ? nullptr : &it->second;
}

void BreachBattles::send_choice_result(Player& player, std::uint8_t result) {
    const Choice* c = choice_of(player.guid());
    ByteBuffer b;
    b.write_u8(result);
    b.write_u32(cycle_.battle_id);
    b.write_u32(c ? c->brecha_id : 0);
    b.write_u8(c ? static_cast<std::uint8_t>(c->side) : 0);
    b.write_u8(c ? static_cast<std::uint8_t>(c->mode) : 0);
    world_.send_to(player, {Opcode::SMSG_BATTLE_CHOICE_RESULT, std::move(b)});
}

void BreachBattles::send_state(Player& player) {
    std::map<std::uint32_t, std::uint32_t> own_side;  // R12: only numbers of the player's own faction
    for (const auto& [guid, c] : choices_) {
        if (c.faction == player.faction) ++own_side[c.brecha_id];
    }
    const std::int64_t t = now();
    ByteBuffer b;
    b.write_u32(cycle_.battle_id);
    b.write_u8(static_cast<std::uint8_t>(cycle_.status));
    b.write_u64(static_cast<std::uint64_t>(cycle_.bell_at));
    b.write_u32(static_cast<std::uint32_t>(std::max<std::int64_t>(0, cycle_.bell_at - t)));
    std::vector<const BrechaState*> visible;
    for (const auto& [id, s] : brechas_) {
        if (s.owner == player.faction || can_attack(s, player.faction)) visible.push_back(&s);
    }
    b.write_u8(static_cast<std::uint8_t>(std::min<std::size_t>(255, visible.size())));
    for (std::size_t i = 0; i < visible.size() && i < 255; ++i) {
        const BrechaState& s = *visible[i];
        b.write_u32(s.brecha_id);
        b.write_u32(s.region_id);
        b.write_u8(static_cast<std::uint8_t>(s.owner));
        b.write_u16(s.category_id);
        b.write_u8(cycle_.battle_id <= s.grace_until_battle ? 1 : 0);
        b.write_u8(can_attack(s, player.faction) ? 1 : 0);
        b.write_u8(s.owner == player.faction ? 1 : 0);
        b.write_u8(estimate(own_side[s.brecha_id]));
    }
    const Choice* c = choice_of(player.guid());
    b.write_u32(c ? c->brecha_id : 0);
    b.write_u8(c ? static_cast<std::uint8_t>(c->side) : 0);
    b.write_u8(c ? static_cast<std::uint8_t>(c->mode) : 0);
    const std::size_t supplies = c ? std::min<std::size_t>(255, c->supplies.size()) : 0;
    b.write_u8(static_cast<std::uint8_t>(supplies));
    for (std::size_t i = 0; i < supplies; ++i) b.write_u32(c->supplies[i]);
    world_.send_to(player, {Opcode::SMSG_BATTLE_STATE, std::move(b)});
}

void BreachBattles::handle_state_query(Session& session, Packet&) {
    Player* player = world_.player_of(session);
    if (!player) return;
    const std::uint64_t ms = world_.now_ms();
    if (auto it = last_state_ms_.find(player->guid().raw); it != last_state_ms_.end() && ms - it->second < settings_.state_cooldown_ms) {
        return;  // R: 1 every 5 s
    }
    last_state_ms_[player->guid().raw] = ms;
    send_state(*player);
}

void BreachBattles::return_supplies(Player& player, const std::vector<std::uint32_t>& items) {
    if (items.empty()) return;
    auto* inventory = world_.services().get<IInventory>();
    if (!inventory) return;
    for (std::uint32_t item : items) inventory->add_item(player, item, 1, true);
}

void BreachBattles::persist_choice(const Choice& c) {
    const auto id = cycle_.battle_id;
    const auto t = now();
    struct Row { std::uint32_t item; std::string group; std::int64_t bonus; };
    std::vector<Row> rows;
    for (std::uint32_t item : c.supplies) {
        const SupplyData& data = content_->supplies.at(item);
        rows.push_back({item, data.group, data.bonus_milli});
    }
    world_.characters_db().post([id, c, rows, t](db::Database& db) {
        db::Transaction tx(db);
        db.prepare(
              "INSERT INTO battle_choice (battle_id, character_guid, account_id, brecha_id, side, druid_mode, faction, level,"
              " class_id, race_id, power, chosen_at, updated_at) VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13)"
              " ON CONFLICT(battle_id, character_guid) DO UPDATE SET brecha_id = ?4, side = ?5, druid_mode = ?6, level = ?8,"
              " power = ?11, updated_at = ?13")
            .bind(1, id)
            .bind(2, as_int(c.guid))
            .bind(3, c.account_id)
            .bind(4, c.brecha_id)
            .bind(5, static_cast<int>(c.side))
            .bind(6, static_cast<int>(c.mode))
            .bind(7, static_cast<int>(c.faction))
            .bind(8, static_cast<int>(c.level))
            .bind(9, static_cast<int>(c.class_id))
            .bind(10, static_cast<int>(c.race_id))
            .bind(11, c.power)
            .bind(12, c.chosen_at)
            .bind(13, t)
            .run();
        db.prepare("DELETE FROM battle_supply WHERE battle_id = ?1 AND character_guid = ?2 AND status = 'locked'")
            .bind(1, id)
            .bind(2, as_int(c.guid))
            .run();
        auto insert = db.prepare(
            "INSERT OR REPLACE INTO battle_supply (battle_id, character_guid, item_id, supply_group, bonus_milli, status)"
            " VALUES (?1, ?2, ?3, ?4, ?5, 'locked')");
        for (const auto& r : rows) {
            insert.reset();
            insert.bind(1, id).bind(2, as_int(c.guid)).bind(3, r.item).bind(4, r.group).bind(5, r.bonus).run();
        }
        tx.commit();
    });
}

void BreachBattles::handle_choose(Session& session, Packet& packet) {
    Player* player = world_.player_of(session);
    if (!player) return;
    auto brecha_id = packet.payload.read_u32();
    auto side_raw = packet.payload.read_u8();
    auto mode_raw = packet.payload.read_u8();
    auto count = packet.payload.read_u8();
    if (!brecha_id || !side_raw || !mode_raw || !count || *side_raw > 1 || *mode_raw > 2) return;  // malformed: dropped
    std::vector<std::uint32_t> items;
    for (std::uint8_t i = 0; i < *count; ++i) {
        auto item = packet.payload.read_u32();
        if (!item) return;
        items.push_back(*item);
    }
    const auto side = static_cast<Side>(*side_raw);
    auto mode = static_cast<DruidMode>(*mode_raw);
    const std::uint64_t guid = player->guid().raw;
    auto reply = [&](R result) { send_choice_result(*player, static_cast<std::uint8_t>(result)); };

    if (cycle_.status != CycleStatus::open) return reply(R::BATTLE_CHOICE_LOCKED);
    const std::uint64_t ms = world_.now_ms();
    if (auto it = last_choice_ms_.find(guid); it != last_choice_ms_.end() && ms - it->second < settings_.choice_cooldown_ms) {
        return reply(R::BATTLE_CHOICE_THROTTLED);
    }
    if (player->level < settings_.min_level) return reply(R::BATTLE_CHOICE_LEVEL_TOO_LOW);
    auto brecha = brechas_.find(*brecha_id);
    if (brecha == brechas_.end()) return reply(R::BATTLE_CHOICE_INVALID_BRECHA);
    const bool valid_side = side == Side::defense ? brecha->second.owner == player->faction : can_attack(brecha->second, player->faction);
    if (!valid_side) return reply(R::BATTLE_CHOICE_INVALID_BRECHA);
    if (const auto* zones = world_.services().get<IZones>(); zones && !zones->region_discovered(*player, brecha->second.region_id)) {
        return reply(R::BATTLE_CHOICE_NOT_DISCOVERED);
    }
    // Classes with mode-dependent effects in the formula data (the druid) must pick a mode (R8).
    const auto& effects = content_->formula.class_effects;
    const bool needs_mode = std::any_of(effects.begin(), effects.end(), [&](const ClassEffect& e) {
        return e.class_id == player->class_id && e.mode != DruidMode::none;
    });
    if (needs_mode) {
        if (mode == DruidMode::none) return reply(R::BATTLE_CHOICE_INVALID_MODE);
    } else {
        mode = DruidMode::none;
    }

    // Supplies (R9): known, for this faction and side, one per group, in the bags.
    const Choice* old = choice_of(player->guid());
    const std::vector<std::uint32_t> old_supplies = old ? old->supplies : std::vector<std::uint32_t>{};
    auto* inventory = world_.services().get<IInventory>();
    if (items.size() > kMaxSupplies || (!items.empty() && !inventory)) return reply(R::BATTLE_CHOICE_INVALID_SUPPLY);
    std::set<std::string> groups;
    for (std::uint32_t item : items) {
        auto it = content_->supplies.find(item);
        if (it == content_->supplies.end()) return reply(R::BATTLE_CHOICE_INVALID_SUPPLY);
        const SupplyData& s = it->second;
        if (s.faction != Faction::none && s.faction != player->faction) return reply(R::BATTLE_CHOICE_INVALID_SUPPLY);
        if ((s.side == SupplySide::attack && side != Side::attack) || (s.side == SupplySide::defense && side != Side::defense)) {
            return reply(R::BATTLE_CHOICE_INVALID_SUPPLY);
        }
        if (!groups.insert(s.group).second) return reply(R::BATTLE_CHOICE_INVALID_SUPPLY);
        const bool already_locked = std::find(old_supplies.begin(), old_supplies.end(), item) != old_supplies.end();
        if (inventory->count_item(*player, item) + (already_locked ? 1u : 0u) < 1) return reply(R::BATTLE_CHOICE_INVALID_SUPPLY);
    }

    // Valid: swap the locked supplies and store the choice.
    return_supplies(*player, old_supplies);
    for (std::uint32_t item : items) inventory->remove_item(*player, item, 1);
    Choice c;
    c.guid = guid;
    c.account_id = player->account_id;
    c.brecha_id = *brecha_id;
    c.side = side;
    c.mode = mode;
    c.faction = player->faction;
    c.level = player->level;
    c.class_id = player->class_id;
    c.race_id = player->race_id;
    const auto ilvl = inventory ? std::llround(inventory->average_item_level(*player)) : 0;
    c.power = participant_power(content_->formula.constants, player->level, ilvl);
    c.supplies = items;
    c.chosen_at = old ? old->chosen_at : now();
    const bool changed = old != nullptr;
    choices_[guid] = c;
    last_choice_ms_[guid] = ms;
    persist_choice(c);
    log::info("battle.choice", {{"side", side == Side::attack ? "attack" : "defense"}, {"class_id", static_cast<int>(c.class_id)},
                                {"level_bucket", c.level / 10 * 10}, {"changed", changed}});
    reply(R::BATTLE_CHOICE_OK);
}

void BreachBattles::handle_cancel(Session& session, Packet&) {
    Player* player = world_.player_of(session);
    if (!player) return;
    auto reply = [&](R result) { send_choice_result(*player, static_cast<std::uint8_t>(result)); };
    if (cycle_.status != CycleStatus::open) return reply(R::BATTLE_CHOICE_LOCKED);
    const std::uint64_t guid = player->guid().raw;
    auto it = choices_.find(guid);
    if (it == choices_.end()) return reply(R::BATTLE_CHOICE_NO_CHOICE);
    const std::uint64_t ms = world_.now_ms();
    if (auto last = last_choice_ms_.find(guid); last != last_choice_ms_.end() && ms - last->second < settings_.choice_cooldown_ms) {
        return reply(R::BATTLE_CHOICE_THROTTLED);
    }
    return_supplies(*player, it->second.supplies);
    choices_.erase(it);
    last_choice_ms_[guid] = ms;
    const auto id = cycle_.battle_id;
    world_.characters_db().post([id, guid](db::Database& db) {
        db.prepare("DELETE FROM battle_choice WHERE battle_id = ?1 AND character_guid = ?2").bind(1, id).bind(2, as_int(guid)).run();
        db.prepare("DELETE FROM battle_supply WHERE battle_id = ?1 AND character_guid = ?2 AND status = 'locked'")
            .bind(1, id)
            .bind(2, as_int(guid))
            .run();
    });
    reply(R::BATTLE_CHOICE_CANCELLED);
}

// ----------------------------------------------------------- chronicle ---

void BreachBattles::handle_chronicle(Session& session, Packet& packet) {
    Player* player = world_.player_of(session);
    auto requested = packet.payload.read_u32();
    if (!player || !requested) return;
    const std::uint64_t guid = player->guid().raw;
    const std::uint64_t ms = world_.now_ms();
    if (auto it = last_chronicle_ms_.find(guid); it != last_chronicle_ms_.end() && ms - it->second < settings_.chronicle_cooldown_ms) {
        return;
    }
    last_chronicle_ms_[guid] = ms;
    const std::uint32_t id = *requested == 0 ? last_published_ : *requested;
    const bool in_window = id != 0 && id <= last_published_ && last_published_ - id < settings_.chronicle_history;
    auto text = std::make_shared<std::string>();
    auto found = std::make_shared<bool>(false);
    auto send = [this, guid, id, text, found] {
        Player* p = world_.find_player(ObjectGuid{guid});
        if (!p) return;
        ByteBuffer b;
        b.write_u32(id);
        b.write_u8(*found ? 1 : 0);
        b.write_string(*text);
        world_.send_to(*p, {Opcode::SMSG_BATTLE_CHRONICLE, std::move(b)});
    };
    if (!in_window) return send();
    world_.characters_db().post(
        [id, text, found](db::Database& db) {
            auto q = db.prepare("SELECT text FROM battle_chronicle WHERE battle_id = ?1");
            q.bind(1, id);
            if (q.step()) {
                *text = q.column_text(0);
                *found = true;
            }
        },
        send);
}

void BreachBattles::handle_opt_in(Session& session, Packet& packet) {
    Player* player = world_.player_of(session);
    auto enabled = packet.payload.read_u8();
    if (!player || !enabled) return;
    honor_->set_chronicle_opt_in(*player, *enabled != 0);
}

// ----------------------------------------------------------- IBreaches ---

std::vector<BreachInfo> BreachBattles::brechas() const {
    std::vector<BreachInfo> out;
    for (const auto& [id, s] : brechas_) out.push_back({id, s.region_id, s.owner});
    return out;
}

Faction BreachBattles::owner(std::uint32_t brecha_id) const {
    auto it = brechas_.find(brecha_id);
    return it == brechas_.end() ? Faction::none : it->second.owner;
}

void BreachBattles::replay_battle(std::uint32_t battle_id, std::function<void(bool found, bool match)> done) {
    auto content = content_;
    auto state = std::make_shared<std::pair<bool, bool>>(false, false);
    world_.characters_db().post(
        [content, battle_id, state](db::Database& db) {
            auto version = db.prepare("SELECT formula_version FROM battle_cycle WHERE battle_id = ?1");
            version.bind(1, battle_id);
            if (!version.step()) return;
            const auto formula_version = static_cast<std::uint16_t>(version.column_int(0));
            auto input = load_snapshot(db, battle_id);
            auto stored = load_output(db, battle_id);
            if (!input || !stored) return;
            state->first = true;
            // Only the formula versions shipped with this build can be replayed.
            state->second = formula_version == content->formula.version && resolve_battle(*input, content->formula) == *stored;
        },
        [battle_id, state, done = std::move(done)] {
            if (state->first) {
                log::info("battle.replay_checked", {{"battle_id", battle_id}, {"match", state->second}});
                if (!state->second) {
                    metrics().increment("battle_replay_mismatch_total");
                    log::error("battle.replay_mismatch", {{"battle_id", battle_id}});
                }
            }
            if (done) done(state->first, state->second);
        });
}

}  // namespace tf::breaches
