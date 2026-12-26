#include "game/systems/s20_progression/progression.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s07_death.hpp"
#include "game/core/contracts/s11_mail.hpp"
#include "game/core/contracts/s13_professions.hpp"
#include "game/core/contracts/s15_social.hpp"
#include "game/core/contracts/s16_quests.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/core/contracts/s24_persistence.hpp"
#include "game/core/game_events.hpp"
#include "game/core/kill_credit.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <chrono>
#include <limits>
#include <optional>
#include <vector>

namespace tf::s20 {

namespace {

constexpr std::uint64_t kListQueryIntervalMs = 5000;
constexpr std::uint64_t kSetTitleIntervalMs = 5000;
constexpr std::uint64_t kPrivacyIntervalMs = 5000;
constexpr std::uint64_t kStatisticsIntervalMs = 5000;
constexpr std::size_t kMaxArray = 255;  // arrays carry a u8 count

std::uint32_t saturating_add(std::uint32_t a, std::uint32_t b) {
    return a > std::numeric_limits<std::uint32_t>::max() - b ? std::numeric_limits<std::uint32_t>::max() : a + b;
}

std::size_t index_of(StatisticId stat) { return static_cast<std::size_t>(stat); }

// The lifetime statistic that already counts a "target any" criterion: used
// to evaluate achievements added later (R7).
std::optional<StatisticId> stat_for(CriteriaType type) {
    switch (type) {
        case CriteriaType::kill_creature: return StatisticId::STAT_CREATURES_KILLED;
        case CriteriaType::complete_quest: return StatisticId::STAT_QUESTS_COMPLETED;
        case CriteriaType::discover_region: return StatisticId::STAT_REGIONS_DISCOVERED;
        case CriteriaType::craft_item: return StatisticId::STAT_ITEMS_CRAFTED;
        case CriteriaType::gather_count: return StatisticId::STAT_RESOURCES_GATHERED;
        case CriteriaType::battle_participate: return StatisticId::STAT_BATTLES_PARTICIPATED;
        case CriteriaType::battle_win: return StatisticId::STAT_BATTLES_WON;
        case CriteriaType::brecha_flip: return StatisticId::STAT_BRECHAS_FLIPPED;
        case CriteriaType::honorable_kills: return StatisticId::STAT_HONORABLE_KILLS;
        case CriteriaType::deaths: return StatisticId::STAT_DEATHS;
        case CriteriaType::achievement_points: return StatisticId::STAT_ACHIEVEMENT_POINTS;
        default: return std::nullopt;
    }
}

std::uint8_t array_count(std::size_t n) { return static_cast<std::uint8_t>(std::min(n, kMaxArray)); }

}  // namespace

bool rate_limited(ProgressionState& state, Opcode opcode, std::uint64_t now_ms, std::uint64_t interval_ms) {
    auto& next = state.next_allowed_ms[static_cast<std::uint16_t>(opcode)];
    if (now_ms < next) return true;
    next = now_ms + interval_ms;
    return false;
}

Progression::Progression(World& world, Settings settings, std::shared_ptr<const Catalog> catalog)
    : clock([] { return db::unix_now(); }), world_(world), settings_(settings), catalog_(std::move(catalog)) {}

// ------------------------------------------------------------ IProgression ---

bool Progression::has_achievement(const Player& player, std::uint32_t achievement_id) const {
    const auto* st = player.get<ProgressionState>();
    return st && st->achievements.contains(achievement_id);
}

std::uint32_t Progression::achievement_points(const Player& player) const {
    return statistic(player, StatisticId::STAT_ACHIEVEMENT_POINTS);
}

bool Progression::has_title(const Player& player, std::uint32_t title_id) const {
    const auto* st = player.get<ProgressionState>();
    return st && st->titles.contains(title_id);
}

std::uint32_t Progression::active_title(const Player& player) const {
    const auto* st = player.get<ProgressionState>();
    return st ? st->active_title : 0;
}

bool Progression::show_title_in_chat(const Player& player) const {
    const auto* st = player.get<ProgressionState>();
    return st && st->active_title != 0 && st->show_in_chat;
}

bool Progression::grant_title(Player& player, std::uint32_t title_id, std::string_view source_ref) {
    if (!catalog_->title(title_id)) return false;
    auto& st = state(player);
    if (!st.titles.emplace(title_id, OwnedTitle{clock(), std::string(source_ref)}).second) return false;
    ByteBuffer b;
    b.write_u32(title_id);
    world_.send_to(player, {Opcode::SMSG_TITLE_EARNED, std::move(b)});
    log::info("title.granted", {{"title_id", title_id}, {"source", source_ref}});
    return true;
}

std::uint32_t Progression::statistic(const Player& player, StatisticId stat) const {
    const auto* st = player.get<ProgressionState>();
    return st ? st->stat(stat) : 0;
}

ProgressionState& Progression::state(Player& player) { return player.get_or_add<ProgressionState>(); }

std::uint32_t Progression::current_season_id() const {
    const Season* season = catalog_->season_at(clock());
    return season ? season->id : 0;
}

// ------------------------------------------------------------------ events ---

void Progression::subscribe(EventBus& events) {
    auto online = [this](ObjectGuid guid) -> Player* {
        return guid.type() == GuidType::player ? world_.find_player(guid) : nullptr;
    };
    events.subscribe<CreatureKilled>([this](const CreatureKilled& e) {
        for (Player* player : kill_sharers(world_, e)) {  // the same as its experience: the whole group
            add_stat(*player, StatisticId::STAT_CREATURES_KILLED, 1);
            count(*player, CriteriaType::kill_creature, e.entry, 1);
        }
    });
    events.subscribe<PlayerDied>([this, online](const PlayerDied& e) {
        if (Player* player = online(e.player)) {
            add_stat(*player, StatisticId::STAT_DEATHS, 1);
            count(*player, CriteriaType::deaths, 0, 1);
        }
    });
    events.subscribe<QuestCompleted>([this, online](const QuestCompleted& e) {
        if (Player* player = online(e.player)) {
            add_stat(*player, StatisticId::STAT_QUESTS_COMPLETED, 1);
            count(*player, CriteriaType::complete_quest, e.quest_id, 1);
        }
    });
    events.subscribe<RegionDiscovered>([this, online](const RegionDiscovered& e) {
        if (Player* player = online(e.player)) {
            add_stat(*player, StatisticId::STAT_REGIONS_DISCOVERED, 1);
            count(*player, CriteriaType::discover_region, e.region_id, 1);
        }
    });
    events.subscribe<ItemCrafted>([this, online](const ItemCrafted& e) {
        if (Player* player = online(e.player)) {
            add_stat(*player, StatisticId::STAT_ITEMS_CRAFTED, e.count);
            count(*player, CriteriaType::craft_item, e.item_id, e.count);
        }
    });
    events.subscribe<ResourceGathered>([this, online](const ResourceGathered& e) {
        if (Player* player = online(e.player)) {
            add_stat(*player, StatisticId::STAT_RESOURCES_GATHERED, e.count);
            count(*player, CriteriaType::gather_count, e.item_id, e.count);
        }
    });
    events.subscribe<LevelUp>([this, online](const LevelUp& e) {
        if (Player* player = online(e.player)) set_value(*player, CriteriaType::reach_level, 0, e.new_level);
    });
    events.subscribe<ProfessionSkillUp>([this, online](const ProfessionSkillUp& e) {
        if (Player* player = online(e.player)) set_value(*player, CriteriaType::profession_skill, e.skill_id, e.new_value);
    });
    events.subscribe<ReputationChanged>([this, online](const ReputationChanged& e) {
        if (Player* player = online(e.player)) {
            set_value(*player, CriteriaType::reputation_tier, e.faction_id, static_cast<std::uint32_t>(std::max(0, e.new_value)));
        }
    });
    events.subscribe<HonorableKill>([this, online](const HonorableKill& e) {
        if (Player* player = online(e.killer)) {
            add_stat(*player, StatisticId::STAT_HONORABLE_KILLS, 1);
            add_stat(*player, StatisticId::STAT_HONOR_EARNED, e.honor);
            count(*player, CriteriaType::honorable_kills, 0, 1);
        }
    });
    // R12: whoever comes near later also reads the title.
    events.subscribe<EntityShown>([this, online](const EntityShown& e) {
        const Player* shown = online(e.entity);
        const Player* viewer = online(e.viewer);
        const auto* st = shown && viewer && shown != viewer ? shown->get<ProgressionState>() : nullptr;
        if (st && st->active_title != 0) world_.send_to(*viewer, title_packet(*shown, *st));
    });
    events.subscribe<BreachBattleResolved>([this](const BreachBattleResolved& e) { on_battle_resolved(e.battle_id); });
}

// 18 keeps each participant's result in battle_participant_result. Reading it
// on the DB worker gives the batch the 18 decided (only validated, eligible
// participants count, as R16 and the anti-cheat rules ask), online or not.
void Progression::on_battle_resolved(std::uint64_t battle_id) {
    auto credits = std::make_shared<std::vector<BattleCredit>>();
    world_.characters_db().post(
        [battle_id, credits](db::Database& db) {
            try {
                auto q = db.prepare(
                    "SELECT p.character_guid, p.won, p.honor, p.side, COALESCE(r.old_owner, 0), COALESCE(r.new_owner, 0)"
                    " FROM battle_participant_result p"
                    " LEFT JOIN battle_result r ON r.battle_id = p.battle_id AND r.brecha_id = p.brecha_id"
                    " WHERE p.battle_id = ?1 AND p.eligible = 1");
                q.bind(1, static_cast<std::int64_t>(battle_id));
                while (q.step()) {
                    BattleCredit c;
                    c.guid = static_cast<std::uint64_t>(q.column_int(0));
                    c.won = q.column_int(1) != 0;
                    c.honor = static_cast<std::uint32_t>(std::max<std::int64_t>(0, q.column_int(2)));
                    c.flipped = c.won && q.column_int(4) != q.column_int(5) && q.column_int(5) == q.column_int(3);
                    credits->push_back(c);
                }
            } catch (const std::exception& e) {
                log::error("achievement.battle_read_failed", {{"battle_id", battle_id}, {"error", e.what()}});
            }
        },
        [this, battle_id, credits] {
            std::vector<BattleCredit> offline;
            for (const auto& c : *credits) {
                if (Player* player = world_.find_player(ObjectGuid::make(GuidType::player, c.guid))) {
                    credit_battle(*player, c, battle_id);
                } else {
                    offline.push_back(c);
                }
            }
            if (!offline.empty()) credit_offline_battles(std::move(offline));
        });
}

void Progression::credit_battle(Player& player, const BattleCredit& credit, std::uint64_t battle_id) {
    const EventContext context{battle_id};
    add_stat(player, StatisticId::STAT_BATTLES_PARTICIPATED, 1);
    count(player, CriteriaType::battle_participate, 0, 1, context);
    if (credit.won) {
        add_stat(player, StatisticId::STAT_BATTLES_WON, 1);
        count(player, CriteriaType::battle_win, 0, 1, context);
    }
    if (credit.flipped) {
        add_stat(player, StatisticId::STAT_BRECHAS_FLIPPED, 1);
        count(player, CriteriaType::brecha_flip, 0, 1, context);
    }
    if (credit.honor > 0) add_stat(player, StatisticId::STAT_HONOR_EARNED, credit.honor);
}

// Offline participants: only their statistics move (in the database); their
// criteria catch up from those statistics when they enter the world (R7).
void Progression::credit_offline_battles(std::vector<BattleCredit> credits) {
    const std::uint32_t season = current_season_id();
    world_.characters_db().post([credits = std::move(credits), season](db::Database& db) {
        try {
            db::Transaction tx(db);
            auto add = [&](std::uint64_t guid, StatisticId stat, std::uint32_t amount) {
                if (amount == 0) return;
                db.prepare(
                      "INSERT INTO character_stat (character_guid, stat, value) VALUES (?1, ?2, ?3)"
                      " ON CONFLICT(character_guid, stat) DO UPDATE SET value = value + excluded.value")
                    .bind(1, static_cast<std::int64_t>(guid))
                    .bind(2, static_cast<int>(stat))
                    .bind(3, amount)
                    .run();
                if (season == 0) return;
                db.prepare(
                      "INSERT INTO character_season_stat (season_id, character_guid, stat, value) VALUES (?1, ?2, ?3, ?4)"
                      " ON CONFLICT(season_id, character_guid, stat) DO UPDATE SET value = value + excluded.value")
                    .bind(1, season)
                    .bind(2, static_cast<std::int64_t>(guid))
                    .bind(3, static_cast<int>(stat))
                    .bind(4, amount)
                    .run();
            };
            for (const auto& c : credits) {
                add(c.guid, StatisticId::STAT_BATTLES_PARTICIPATED, 1);
                add(c.guid, StatisticId::STAT_BATTLES_WON, c.won ? 1u : 0u);
                add(c.guid, StatisticId::STAT_BRECHAS_FLIPPED, c.flipped ? 1u : 0u);
                add(c.guid, StatisticId::STAT_HONOR_EARNED, c.honor);
            }
            tx.commit();
        } catch (const std::exception& e) {
            log::error("achievement.offline_credit_failed", {{"error", e.what()}});
        }
    });
}

// ------------------------------------------------------------------ engine ---

void Progression::count(Player& player, CriteriaType type, std::uint32_t target, std::uint32_t amount, EventContext context) {
    if (amount == 0) return;
    auto& st = state(player);
    for (const Criteria* c : catalog_->criteria_for(type, target)) advance_criteria(player, st, *c, amount, false, context);
    if (target != 0) {
        for (const Criteria* c : catalog_->criteria_for(type, 0)) advance_criteria(player, st, *c, amount, false, context);
    }
}

void Progression::set_value(Player& player, CriteriaType type, std::uint32_t target, std::uint32_t value) {
    auto& st = state(player);
    for (const Criteria* c : catalog_->criteria_for(type, target)) advance_criteria(player, st, *c, value, true, {});
    if (target != 0) {
        for (const Criteria* c : catalog_->criteria_for(type, 0)) advance_criteria(player, st, *c, value, true, {});
    }
}

void Progression::add_stat(Player& player, StatisticId stat, std::uint32_t amount) {
    if (amount == 0) return;
    auto& st = state(player);
    auto& lifetime = st.stats[index_of(stat)];
    lifetime = saturating_add(lifetime, amount);
    if (const std::uint32_t season = current_season_id(); season != 0) {
        auto& in_season = st.season_stats[season][index_of(stat)];
        in_season = saturating_add(in_season, amount);
    }
}

void Progression::advance_criteria(Player& player, ProgressionState& st, const Criteria& criteria, std::uint32_t amount,
                                   bool is_value, const EventContext& context) {
    const Achievement* achievement = catalog_->achievement(criteria.achievement_id);
    if (!achievement || st.achievements.contains(achievement->id)) return;
    if (achievement->faction != Faction::none && achievement->faction != player.faction) return;

    auto& counter = st.criteria[criteria.id];
    const std::uint32_t before = counter;
    counter = is_value ? std::max(counter, amount) : saturating_add(counter, amount);
    if (counter != before) {
        st.dirty_criteria.insert(criteria.id);
        dirty_players_.insert(player.guid().raw);
        metrics().increment("achievement_counter_updates_per_event");
    }
    // >= and not "just crossed": a realm first refused once may still come in a later battle.
    if (counter >= criteria.count) try_complete(player, st, *achievement, context);
}

void Progression::try_complete(Player& player, ProgressionState& st, const Achievement& achievement, const EventContext& context) {
    if (st.achievements.contains(achievement.id)) return;
    std::size_t done = 0;
    for (std::uint32_t id : achievement.criteria_ids) {
        const Criteria* c = catalog_->criteria(id);
        const auto it = st.criteria.find(id);
        if (c && it != st.criteria.end() && it->second >= c->count) ++done;
    }
    const std::size_t required = achievement.criteria_required != 0 ? achievement.criteria_required : achievement.criteria_ids.size();
    if (done >= required) earn(player, st, achievement, context);
}

void Progression::earn(Player& player, ProgressionState& st, const Achievement& achievement, const EventContext& context) {
    // R9: a realm first goes to whoever completes it first, and to everyone
    // completing it in that same battle; nobody else afterwards.
    if (achievement.is_first) {
        if (const auto it = realm_firsts_.find(achievement.id); it != realm_firsts_.end()) {
            if (context.battle_id == 0 || it->second != context.battle_id) return;
        } else {
            realm_firsts_[achievement.id] = context.battle_id;
            const std::int64_t now = clock();
            world_.characters_db().post([id = achievement.id, battle = context.battle_id, now](db::Database& db) {
                auto insert = db.prepare("INSERT OR IGNORE INTO realm_first (achievement_id, earned_at, battle_id) VALUES (?1, ?2, ?3)");
                insert.bind(1, id).bind(2, now);
                if (battle != 0) insert.bind(3, static_cast<std::int64_t>(battle));
                else insert.bind_null(3);
                insert.run();
            });
        }
    }

    const std::int64_t now = clock();
    st.achievements[achievement.id] = EarnedAchievement{now, current_season_id()};
    add_stat(player, StatisticId::STAT_ACHIEVEMENT_POINTS, achievement.points);

    if (achievement.reward_title_id != 0) {
        grant_title(player, achievement.reward_title_id, "achievement:" + std::to_string(achievement.id));
    }
    if (achievement.reward_item_template != 0) {
        if (auto* mail = world_.services().get<IMail>()) {
            SystemMail letter;
            letter.receiver = player.guid();
            letter.subject = "mail.achievement_reward";
            letter.body = achievement.name.substr(0, 200);
            letter.items.push_back({achievement.reward_item_template, 1});
            letter.correlation_id = achievement.id;
            mail->send_system_mail(letter);
        }
    }

    announce(player, achievement, now);
    world_.events().publish(AchievementEarned{player.guid(), achievement.id, achievement.points});
    metrics().increment("achievements_earned_total." + std::to_string(achievement.category_id));
    log::info("achievement.earned", {{"achievement_id", achievement.id}, {"char_level", static_cast<int>(player.level)}});
    if (settings_.save_on_achievement) {
        if (auto* persistence = world_.services().get<IPersistence>()) persistence->request_save(player);
    }
    // Points achievements look at the new total.
    set_value(player, CriteriaType::achievement_points, 0, st.stat(StatisticId::STAT_ACHIEVEMENT_POINTS));
}

// R6: always to the player; announced achievements also to whoever is within
// the radius and to the online members of the guild.
void Progression::announce(const Player& player, const Achievement& achievement, std::int64_t earned_at) {
    ByteBuffer b;
    b.write_u64(player.guid().raw);
    b.write_string(player.name);
    b.write_u32(achievement.id);
    b.write_u64(static_cast<std::uint64_t>(earned_at));
    const Packet packet{Opcode::SMSG_ACHIEVEMENT_EARNED, std::move(b)};
    world_.send_to(player, packet);
    if (!achievement.announce) return;

    std::unordered_set<std::uint64_t> told{player.guid().raw};
    if (auto* visibility = world_.services().get<IVisibility>()) {
        const auto* death = world_.services().get<IDeath>();
        for (Player* other : visibility->players_near(player.position, settings_.announce_radius)) {
            if (death && death->is_hidden_from(player, *other)) continue;  // 07, R6
            if (told.insert(other->guid().raw).second) world_.send_to(*other, packet);
        }
    }
    if (auto* social = world_.services().get<ISocial>()) {
        const std::uint32_t guild = social->guild_id(player);
        if (guild != 0) {
            world_.for_each_player([&](Player& other) {
                if (social->guild_id(other) == guild && told.insert(other.guid().raw).second) world_.send_to(other, packet);
            });
        }
    }
}

std::size_t Progression::backfill(Player& player) {
    const auto started = std::chrono::steady_clock::now();
    auto& st = state(player);
    const auto* professions = world_.services().get<IProfessions>();
    const auto* reputation = world_.services().get<IReputation>();
    const auto* quests = world_.services().get<IQuests>();
    const std::size_t earned_before = st.achievements.size();

    for (const auto& [id, c] : catalog_->all_criteria()) {
        const Achievement* a = catalog_->achievement(c.achievement_id);
        if (!a || st.achievements.contains(a->id)) continue;
        if (a->faction != Faction::none && a->faction != player.faction) continue;
        std::uint32_t value = 0;
        switch (c.type) {
            case CriteriaType::reach_level: value = player.level; break;
            case CriteriaType::profession_skill:
                if (professions && c.target_id != 0) value = professions->skill(player, c.target_id);
                break;
            case CriteriaType::reputation_tier:
                if (reputation && c.target_id != 0) value = static_cast<std::uint32_t>(std::max(0, reputation->reputation(player, c.target_id)));
                break;
            case CriteriaType::complete_quest:
                if (c.target_id != 0) {
                    if (quests && quests->is_quest_complete(player, c.target_id)) value = 1;
                    break;
                }
                [[fallthrough]];
            default:
                if (const auto stat = stat_for(c.type); stat && c.target_id == 0) value = st.stat(*stat);
                break;
        }
        auto& counter = st.criteria[id];
        if (value > counter) {
            counter = value;
            st.dirty_criteria.insert(id);
        }
    }
    for (const auto& [id, achievement] : catalog_->achievements()) try_complete(player, st, achievement, {});

    const std::size_t granted = st.achievements.size() - earned_before;
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started).count();
    if (granted > 0) log::info("achievement.backfill", {{"achievements_granted", granted}, {"duration_ms", ms}});
    return granted;
}

bool Progression::revoke_title(Player& player, std::uint32_t title_id) {
    auto& st = state(player);
    if (st.titles.erase(title_id) == 0) return false;
    if (st.active_title == title_id) {
        st.active_title = 0;
        st.show_in_chat = false;
        broadcast_title(player, st);
        world_.events().publish(TitleChanged{player.guid(), 0, false});
    }
    ByteBuffer b;
    b.write_u32(title_id);
    world_.send_to(player, {Opcode::SMSG_TITLE_LOST, std::move(b)});
    // Saves never delete titles (they only insert), so the removal is written here.
    world_.characters_db().post([guid = player.guid().counter(), title_id](db::Database& db) {
        db.prepare("DELETE FROM character_title WHERE character_guid = ?1 AND title_id = ?2")
            .bind(1, static_cast<std::int64_t>(guid))
            .bind(2, title_id)
            .run();
        db.prepare("UPDATE character_active_title SET title_id = NULL, show_in_chat = 0 WHERE character_guid = ?1 AND title_id = ?2")
            .bind(1, static_cast<std::int64_t>(guid))
            .bind(2, title_id)
            .run();
    });
    return true;
}

void Progression::load_realm_firsts(db::Database& db) {
    auto q = db.prepare("SELECT achievement_id, COALESCE(battle_id, 0) FROM realm_first");
    while (q.step()) realm_firsts_[static_cast<std::uint32_t>(q.column_int(0))] = static_cast<std::uint64_t>(q.column_int(1));
}

// ------------------------------------------------------------ client lists ---

void Progression::on_enter_world(Player& player) {
    backfill(player);
    auto& st = state(player);
    send_all_achievements(player, player, st);
    std::set<std::uint32_t> all;
    for (const auto& [id, counter] : st.criteria) all.insert(id);
    send_criteria(player, st, all);
    st.dirty_criteria.clear();
    send_known_titles(player, st);
    send_privacy(player, st);
}

void Progression::send_all_achievements(Player& to, const Player& about, const ProgressionState& st) {
    std::vector<std::pair<std::uint32_t, std::int64_t>> list;
    for (const auto& [id, earned] : st.achievements) list.emplace_back(id, earned.earned_at);
    std::size_t sent = 0;
    do {  // at least one packet, even with no achievements
        const std::size_t n = std::min(kMaxArray, list.size() - sent);
        ByteBuffer b;
        b.write_u64(about.guid().raw);
        b.write_u32(st.stat(StatisticId::STAT_ACHIEVEMENT_POINTS));
        b.write_u8(sent + n == list.size() ? 1 : 0);
        b.write_u8(array_count(n));
        for (std::size_t i = sent; i < sent + n; ++i) {
            b.write_u32(list[i].first);
            b.write_u64(static_cast<std::uint64_t>(list[i].second));
        }
        world_.send_to(to, {Opcode::SMSG_ALL_ACHIEVEMENTS, std::move(b)});
        sent += n;
    } while (sent < list.size());
}

void Progression::send_criteria(Player& to, const ProgressionState& st, const std::set<std::uint32_t>& ids) {
    std::vector<std::pair<std::uint32_t, std::uint32_t>> list;
    for (std::uint32_t id : ids) {
        if (const auto it = st.criteria.find(id); it != st.criteria.end()) list.emplace_back(id, it->second);
    }
    for (std::size_t sent = 0; sent < list.size();) {
        const std::size_t n = std::min(kMaxArray, list.size() - sent);
        ByteBuffer b;
        b.write_u8(array_count(n));
        for (std::size_t i = sent; i < sent + n; ++i) {
            b.write_u32(list[i].first);
            b.write_u32(list[i].second);
        }
        world_.send_to(to, {Opcode::SMSG_CRITERIA_UPDATE, std::move(b)});
        sent += n;
    }
}

void Progression::send_known_titles(Player& player, const ProgressionState& st) {
    ByteBuffer b;
    b.write_u32(st.active_title);
    b.write_u8(st.show_in_chat ? 1 : 0);
    b.write_u8(array_count(st.titles.size()));
    std::size_t n = 0;
    for (const auto& [id, owned] : st.titles) {
        if (n++ == kMaxArray) break;
        b.write_u32(id);
    }
    world_.send_to(player, {Opcode::SMSG_KNOWN_TITLES, std::move(b)});
}

void Progression::send_privacy(Player& player, const ProgressionState& st) {
    ByteBuffer b;
    b.write_u8(st.hide_public ? 1 : 0);
    b.write_u8(st.hide_ingame ? 1 : 0);
    world_.send_to(player, {Opcode::SMSG_PRIVACY, std::move(b)});
}

Packet Progression::title_packet(const Player& player, const ProgressionState& st) {
    ByteBuffer b;
    b.write_u64(player.guid().raw);
    b.write_u32(st.active_title);
    b.write_u8(st.show_in_chat ? 1 : 0);
    return {Opcode::SMSG_TITLE_CHANGED, std::move(b)};
}

void Progression::broadcast_title(const Player& player, const ProgressionState& st) {
    const Packet packet = title_packet(player, st);
    if (auto* visibility = world_.services().get<IVisibility>()) {
        visibility->send_to_nearby(player, packet, true);
    } else {
        world_.send_to(player, packet);
    }
}

void Progression::update() {
    const std::uint64_t now = world_.now_ms();
    for (auto it = dirty_players_.begin(); it != dirty_players_.end();) {
        Player* player = world_.find_player(ObjectGuid{*it});
        auto* st = player ? player->get<ProgressionState>() : nullptr;
        if (!st || st->dirty_criteria.empty()) {
            it = dirty_players_.erase(it);
            continue;
        }
        if (now < st->next_criteria_flush_ms) {
            ++it;
            continue;
        }
        send_criteria(*player, *st, st->dirty_criteria);
        st->dirty_criteria.clear();
        st->next_criteria_flush_ms = now + settings_.criteria_flush_ms;
        it = dirty_players_.erase(it);
    }
}

// ---------------------------------------------------------------- handlers ---

Player* Progression::player_in_world(Session& session) { return world_.player_of(session); }

void Progression::handle_achievement_list_query(Session& session, Packet& packet) {
    Player* player = player_in_world(session);
    const auto guid = packet.payload.read_u64();
    if (!player || !guid) return;
    auto& st = state(*player);
    if (rate_limited(st, Opcode::CMSG_ACHIEVEMENT_LIST_QUERY, world_.now_ms(), kListQueryIntervalMs)) return;

    if (*guid == player->guid().raw) {
        send_all_achievements(*player, *player, st);
        std::set<std::uint32_t> all;
        for (const auto& [id, counter] : st.criteria) all.insert(id);
        send_criteria(*player, st, all);
        return;
    }
    Player* target = world_.find_player(ObjectGuid{*guid});
    if (!target) return;
    bool allowed = false;
    if (auto* visibility = world_.services().get<IVisibility>()) {
        allowed = target->position.map_id == player->position.map_id &&
                  visibility->distance(*player, *target) <= settings_.announce_radius;
    }
    if (auto* social = world_.services().get<ISocial>(); social && !allowed) {
        const std::uint32_t group = social->group_id(*player);
        const std::uint32_t guild = social->guild_id(*player);
        allowed = (group != 0 && group == social->group_id(*target)) || (guild != 0 && guild == social->guild_id(*target));
    }
    if (allowed) send_all_achievements(*player, *target, state(*target));  // never their criteria
}

void Progression::handle_set_title(Session& session, Packet& packet) {
    Player* player = player_in_world(session);
    const auto title_id = packet.payload.read_u32();
    const auto show = packet.payload.read_u8();
    if (!player || !title_id || !show) return;
    auto& st = state(*player);
    auto reply = [&](TitleResult result) {
        ByteBuffer b;
        b.write_u8(static_cast<std::uint8_t>(result));
        b.write_u32(*title_id);
        world_.send_to(*player, {Opcode::SMSG_SET_TITLE_RESULT, std::move(b)});
    };
    if (rate_limited(st, Opcode::CMSG_SET_TITLE, world_.now_ms(), kSetTitleIntervalMs)) return reply(TitleResult::TITLE_RATE_LIMITED);
    if (*title_id != 0 && !st.titles.contains(*title_id)) return reply(TitleResult::TITLE_NOT_OWNED);

    st.active_title = *title_id;
    st.show_in_chat = *title_id != 0 && *show != 0;
    reply(TitleResult::TITLE_OK);
    broadcast_title(*player, st);
    world_.events().publish(TitleChanged{player->guid(), st.active_title, st.show_in_chat});
}

void Progression::handle_set_privacy(Session& session, Packet& packet) {
    Player* player = player_in_world(session);
    const auto hide_public = packet.payload.read_u8();
    const auto hide_ingame = packet.payload.read_u8();
    if (!player || !hide_public || !hide_ingame) return;
    auto& st = state(*player);
    if (!rate_limited(st, Opcode::CMSG_SET_PRIVACY, world_.now_ms(), kPrivacyIntervalMs)) {
        st.hide_ingame = *hide_ingame != 0;
        // R20: hiding is always allowed. Showing yourself outside the game
        // needs to know whether the account is protected (a minor), which
        // system 01 does not tell the world yet: refused for everyone until then.
        if (*hide_public != 0) st.hide_public = true;
    }
    send_privacy(*player, st);
}

void Progression::handle_statistics_query(Session& session, Packet& /*packet*/) {
    Player* player = player_in_world(session);
    if (!player) return;
    auto& st = state(*player);
    if (rate_limited(st, Opcode::CMSG_STATISTICS_QUERY, world_.now_ms(), kStatisticsIntervalMs)) return;
    ByteBuffer b;
    b.write_u8(static_cast<std::uint8_t>(kStatCount));
    for (std::size_t i = 0; i < kStatCount; ++i) {
        b.write_u8(static_cast<std::uint8_t>(i));
        b.write_u32(st.stats[i]);
    }
    world_.send_to(*player, {Opcode::SMSG_STATISTICS, std::move(b)});
}

}  // namespace tf::s20
