#include "tools/playthrough/playthrough.hpp"

#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s04_experience.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s07_death.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s09_items.hpp"
#include "game/core/contracts/s11_money.hpp"
#include "game/core/contracts/s12_loot.hpp"
#include "game/core/contracts/s17_zones.hpp"
#include "game/core/contracts/s21_movement.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/core/contracts/s25_dungeons.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s06_spells/spells.hpp"
#include "game/systems/s10_inventory/inventory.hpp"
#include "game/systems/s16_quests/quests.hpp"
#include "game/world.hpp"
#include "tests/support/test_world.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <deque>
#include <iomanip>
#include <limits>
#include <map>
#include <optional>
#include <set>
#include <unordered_map>

namespace tf::playthrough {

namespace {

using std::chrono::milliseconds;
using s16::ObjectiveType;
using s16::QuestTemplate;

constexpr float kRunSpeed = 6.4f;      // tiles per second, running
constexpr float kDetour = 1.25f;       // a real way against a straight line
constexpr float kPostSpeed = 12.0f;    // post houses (s17_zones/travel.json)
constexpr float kNear = 45.0f;         // closer than this it always walks
constexpr double kHour = 3'600'000.0;
constexpr std::uint64_t kQuestBudgetMs = 40 * 60'000;  // on one objective, before leaving it for later

float gap(const Position& a, const Position& b) {
    return a.map_id != b.map_id ? 1e6f : std::hypot(a.x - b.x, a.y - b.y);
}

bool has_flag(const CreatureInfo& info, NpcFlag flag) { return (info.npc_flags & static_cast<std::uint32_t>(flag)) != 0; }

// The seconds one enemy takes on average in a dungeon played alone or in a group.
constexpr int kDungeonPackSeconds = 25;
constexpr int kDungeonBossSeconds = 180;

class Hero {
public:
    explicit Hero(const Options& options)
        : options_(options),
          tw_({"*"}, "Combat.RandomSeed = " + std::to_string(options.seed) + "\nSpells.RandomSeed = " + std::to_string(options.seed) +
                         "\nLoot.RandomSeed = " + std::to_string(options.seed) + "\nCreatures.Seed = " + std::to_string(1346 + options.seed) + "\nCharacters.EnumIntervalMs = 0\n"),
          client_(tw_.connect()) {
        if (!tw_.installed_ok()) throw std::runtime_error("the server does not start: check its data");
        step(50);
        const auto start = terrain().start_location(options.race);
        if (!start) throw std::runtime_error("this race has no start");
        test::PlayerSpec spec;
        spec.name = "Peregrino";
        spec.race_id = options.race;
        spec.class_id = options.class_id;
        spec.faction = options.race <= 4 ? Faction::seal : Faction::veil;
        spec.position = {start->map_id, start->x, start->y, Facing::south};
        guid_ = tw_.spawn_player(client_, spec).guid();
        world().events().subscribe<XpGained>([this](const XpGained& e) {
            if (e.player != guid_) return;
            row().total_xp += e.amount;
            if (e.source == XpSource::quest) row().quest_xp += e.amount;
        });
        world().events().subscribe<LevelUp>([this](const LevelUp& e) {
            if (e.player != guid_) return;
            for (int level = e.old_level + 1; level <= e.new_level; ++level) {
                LevelRow next;
                next.level = static_cast<std::uint8_t>(level);
                next.hours = hours();
                report_.levels.push_back(next);
            }
            level_changed_ = true;
        });
        world().events().subscribe<CreatureKilled>([this](const CreatureKilled& e) {
            if (e.tapped_by == guid_ || e.killer == guid_) {
                ++row().kills;
                ++kills_of_[e.entry];
            }
        });
        world().events().subscribe<PlayerDied>([this](const PlayerDied& e) {
            if (e.player != guid_) return;
            ++row().deaths;
            ++report_.deaths;
            const Entity* killer = world().find_entity(e.killer);
            const auto* beast = dynamic_cast<const Creature*>(killer);
            if (beast) ++killers_[beast->entry];
            trace("DIES to " + (beast ? name_of(beast->entry) + " " + std::to_string(beast->level) : std::string("?")) + ", " + std::to_string(enemies_now_) +
                  " on it at " + std::to_string(static_cast<int>(me().position.x)) + "," + std::to_string(static_cast<int>(me().position.y)));
        });
        world().events().subscribe<QuestCompleted>([this](const QuestCompleted& e) {
            if (e.player != guid_) return;
            ++row().quests;
            ++report_.quests;
        });
        report_.levels.push_back({});
        world().events().publish(PlayerEnteredWorld{guid_, true});
        step(500);
        find_npcs();
        find_story();
        if (options_.trace) census();
    }

    Report run() {
        while (hours() < options_.max_hours && !finished()) {
            if (dead()) {
                come_back();
                continue;
            }
            level_changed_ = false;
            if (needs_town()) visit_town();
            const auto goal = choose_goal();
            if (!goal) {
                grind();
                continue;
            }
            idle_since_ms_ = 0;
            pursue(*goal);
        }
        close_report();
        return std::move(report_);
    }

private:
    // ----------------------------------------------------- the server ---

    World& world() { return tw_.world(); }
    template <class T>
    T& service() { return *world().services().get<T>(); }
    ITerrain& terrain() { return service<ITerrain>(); }
    IUnitStats& stats() { return service<IUnitStats>(); }
    ICombat& combat() { return service<ICombat>(); }
    ICreatures& creatures() { return service<ICreatures>(); }
    IItems& items() { return service<IItems>(); }
    spells::Spells& spells() { return static_cast<spells::Spells&>(service<ISpells>()); }
    s16::QuestService& quests() { return static_cast<s16::QuestService&>(service<IQuests>()); }
    s10::Inventory& inventory() { return static_cast<s10::Inventory&>(service<IInventory>()); }
    Player& me() { return *world().find_player(guid_); }
    int level() { return me().level; }
    LevelRow& row() { return report_.levels.back(); }
    double hours() { return static_cast<double>(world().now_ms()) / kHour; }
    bool dead() { return service<IDeath>().is_dead(me()); }
    float health() { return static_cast<float>(stats().health(me())) / static_cast<float>(std::max(1u, stats().max_health(me()))); }
    float power() {
        const auto max = stats().max_power(me());
        return max == 0 ? 1.0f : static_cast<float>(stats().power(me())) / static_cast<float>(max);
    }
    bool uses_mana() { return stats().power_type(me()) == PowerType::mana; }
    std::string name_of(std::uint32_t entry) {
        const auto* info = creatures().info(entry);
        return info ? info->name + " (" + std::to_string(entry) + ")" : std::to_string(entry);
    }
    void trace(const std::string& what) {
        if (!options_.trace) return;
        *options_.trace << std::fixed << std::setprecision(2) << hours() << "h L" << level() << " hp"
                        << static_cast<int>(health() * 100) << "  " << what << "\n";
    }

    // ------------------------------------------------- time and wire ---

    void step(int ms) {
        const auto now = world().now_ms();
        if (now >= next_ping_ms_) {
            next_ping_ms_ = now + 5'000;
            client_.send(Opcode::CMSG_PING, [](ByteBuffer& b) { b.write_u32(1); });
        }
        tw_.tick(milliseconds(ms));
        for (auto& packet : client_.take_received()) receive(packet);
    }

    void receive(Packet& packet) {
        auto& b = packet.payload;
        switch (packet.opcode) {
            case Opcode::SMSG_SPELL_FAILED: {
                const auto caster = b.read_u64();
                b.read_u32();
                const auto spell = b.read_u32();
                const auto reason = b.read_u8();
                if (caster && *caster == guid_.raw && spell && reason) {
                    last_failure_ = static_cast<SpellFailReason>(*reason);
                    not_before_[*spell] = world().now_ms() + 1'000;
                }
                break;
            }
            case Opcode::SMSG_LOOT_RESPONSE:
                b.read_u64();
                loot_id_ = b.read_u32().value_or(0);
                break;
            case Opcode::SMSG_QUEST_RESULT:
                b.read_u32();
                quest_result_ = static_cast<QuestResult>(b.read_u8().value_or(0));
                break;
            case Opcode::SMSG_LIST_INVENTORY: {
                offers_.clear();
                b.read_u64();
                b.read_u8();
                const int count = b.read_u8().value_or(0);
                for (int i = 0; i < count; ++i) {
                    Offer offer;
                    offer.item = b.read_u32().value_or(0);
                    offer.price = b.read_u32().value_or(0);
                    offer.stock = b.read_i32().value_or(0);
                    offer.batch = b.read_u32().value_or(1);
                    offers_.push_back(offer);
                }
                break;
            }
            default: break;
        }
    }

    // Time that goes by without playing: the way to somewhere, with the
    // character out of reach of everybody.
    void pass(double seconds) {
        for (; seconds > 0 && !dead(); seconds -= 1.0) step(1000);
    }

    // --------------------------------------------------------- moving ---

    // Tiles on foot from `from` (breadth first), to go somewhere or away from it.
    struct Reach {
        static constexpr int kRadius = 48;
        static constexpr int kSide = 2 * kRadius + 1;
        int cx = 0, cy = 0;
        std::vector<std::int32_t> previous = std::vector<std::int32_t>(static_cast<std::size_t>(kSide * kSide), -1);
        std::vector<std::int32_t> order;
        static Position centre(const Reach& r, std::int32_t cell, std::uint32_t map) {
            return {map, static_cast<float>(r.cx + cell % kSide - kRadius) + 0.5f, static_cast<float>(r.cy + cell / kSide - kRadius) + 0.5f,
                    Facing::south};
        }
        std::optional<std::int32_t> cell(const Position& p) const {
            const int x = static_cast<int>(std::floor(p.x)) - cx + kRadius, y = static_cast<int>(std::floor(p.y)) - cy + kRadius;
            if (x < 0 || y < 0 || x >= kSide || y >= kSide) return std::nullopt;
            return y * kSide + x;
        }
    };

    // Who would jump on it on the way, and from how far.
    struct Danger { float x = 0, y = 0, radius = 0; };
    std::vector<Danger> dangers(const Position& except) {
        std::vector<Danger> out;
        around(me().position, 60.0f, [&](Creature& c) {
            if (!alive(c) || !hostile(c) || !aggressive(c) || gap(c.position, except) < 0.1f || c.level < level() - 7) return;
            const float sight = std::clamp(6.0f + static_cast<float>(c.level - level()) / 2.0f, 2.0f, 12.0f) + 1.5f;
            if (gap(c.position, me().position) > sight) out.push_back({c.position.x, c.position.y, sight});
        });
        return out;
    }

    // Stops as soon as `done` says so.
    template <class Done>
    std::optional<std::int32_t> flood(Reach& reach, const Position& from, int radius, Done done, const std::vector<Danger>& avoid = {}) {
        reach.cx = static_cast<int>(std::floor(from.x));
        reach.cy = static_cast<int>(std::floor(from.y));
        const std::int32_t start = Reach::kRadius * Reach::kSide + Reach::kRadius;
        reach.previous[static_cast<std::size_t>(start)] = start;
        reach.order.push_back(start);
        auto free = [&](int x, int y) {
            const float at_x = static_cast<float>(reach.cx + x) + 0.5f, at_y = static_cast<float>(reach.cy + y) + 0.5f;
            for (const auto& d : avoid) {
                if ((at_x - d.x) * (at_x - d.x) + (at_y - d.y) * (at_y - d.y) < d.radius * d.radius) return false;
            }
            return terrain().is_walkable(from.map_id, static_cast<float>(reach.cx + x) + 0.5f, static_cast<float>(reach.cy + y) + 0.5f);
        };
        for (std::size_t next = 0; next < reach.order.size(); ++next) {
            const auto cell = reach.order[next];
            if (done(Reach::centre(reach, cell, from.map_id))) return cell;
            const int x = cell % Reach::kSide - Reach::kRadius, y = cell / Reach::kSide - Reach::kRadius;
            static constexpr std::array<std::array<int, 2>, 8> kAround{{{1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, 1}, {1, -1}, {-1, 1}, {-1, -1}}};
            for (const auto& [dx, dy] : kAround) {
                const int nx = x + dx, ny = y + dy;
                if (std::abs(nx) > radius || std::abs(ny) > radius) continue;
                auto& seen = reach.previous[static_cast<std::size_t>((ny + Reach::kRadius) * Reach::kSide + nx + Reach::kRadius)];
                if (seen >= 0 || !free(nx, ny)) continue;
                if (dx != 0 && dy != 0 && (!free(x + dx, y) || !free(x, y + dy))) continue;  // corners are not cut
                seen = cell;
                reach.order.push_back((ny + Reach::kRadius) * Reach::kSide + nx + Reach::kRadius);
            }
        }
        return std::nullopt;
    }

    void move_input(std::uint8_t direction) {
        client_.send(Opcode::CMSG_MOVE_INPUT, [&](ByteBuffer& b) {
            b.write_u32(++move_sequence_);
            b.write_u8(direction);
            b.write_u8(1);  // running
        });
        step(50);
    }

    static std::uint8_t direction_to(const Position& from, const Position& to) {
        const float dx = to.x - from.x, dy = to.y - from.y;
        const float ax = std::abs(dx), ay = std::abs(dy);
        const bool horizontal = ax > 0.4142f * ay && ax > 0.05f, vertical = ay > 0.4142f * ax && ay > 0.05f;
        const int column = horizontal ? (dx > 0 ? 1 : -1) : 0, line = vertical ? (dy > 0 ? 1 : -1) : 0;
        static constexpr std::uint8_t kDirections[3][3] = {{8, 1, 2}, {7, 0, 3}, {6, 5, 4}};
        return kDirections[line + 1][column + 1];
    }

    // Walks on foot up to `range` tiles from there. Stops if something attacks.
    // False if there is no way or it was interrupted.
    bool walk_to(const Position& target, float range, bool stop_if_attacked = true) {
        if (gap(me().position, target) <= range) return true;
        const Position from = me().position;
        auto arrived = [&](const Position& p) { return gap(p, target) <= std::max(range, 0.75f); };
        // Round the enemies if there is a way; through them if there is not.
        std::optional<Reach> safe(std::in_place);
        std::optional<std::int32_t> end;
        if (stop_if_attacked) end = flood(*safe, from, Reach::kRadius, arrived, dangers(target));
        if (!end) {
            safe.emplace();
            end = flood(*safe, from, Reach::kRadius, arrived);
        }
        const Reach& reach = *safe;
        if (!end) return false;
        std::vector<Position> way;
        for (auto cell = *end; reach.previous[static_cast<std::size_t>(cell)] != cell; cell = reach.previous[static_cast<std::size_t>(cell)]) {
            way.push_back(Reach::centre(reach, cell, from.map_id));
        }
        if (way.empty()) way.push_back(target);
        std::reverse(way.begin(), way.end());
        std::size_t next = 0;
        int lost = 0;
        while (next < way.size()) {
            if (dead()) return false;
            if (stop_if_attacked && !attackers().empty()) return false;
            if (gap(me().position, target) <= range) return true;
            const Position before = me().position;
            if (gap(before, way[next]) < 0.36f) {
                ++next;
                continue;
            }
            move_input(direction_to(before, way[next]));
            if (gap(before, me().position) < 0.02f && ++lost > 40) return false;
        }
        return gap(me().position, target) <= range + 1.0f;
    }

    double way_seconds(const Position& from, const Position& to) {
        if (from.map_id != to.map_id) return 600.0;
        const double on_foot = gap(from, to) * kDetour / kRunSpeed;
        if (gap(from, to) < 250.0f) return on_foot;
        const Position* leave = nullptr;
        const Position* arrive = nullptr;
        for (const auto& post : known_posts_) {
            if (!leave || gap(from, post) < gap(from, *leave)) leave = &post;
            if (!arrive || gap(to, post) < gap(to, *arrive)) arrive = &post;
        }
        if (!leave || leave == arrive) return on_foot;
        const double by_post = (gap(from, *leave) + gap(*arrive, to)) * kDetour / kRunSpeed + gap(*leave, *arrive) * kDetour / kPostSpeed + 10;
        return std::min(on_foot, by_post);
    }

    // Far places: the time of the way goes by and it appears some tiles before
    // the end of it, on ground from which the place can be walked to.
    bool travel(const Position& to, float range = 2.0f) {
        if (gap(me().position, to) <= kNear) {
            if (walk_to(to, range)) return true;
            if (dead() || !attackers().empty()) return false;
        }
        const double seconds = way_seconds(me().position, to);
        const Position from = me().position;
        service<IVisibility>().relocate(me(), away_);
        row().travel_minutes += seconds / 60.0;
        pass(seconds);
        Reach reach;
        Position land = to;
        float best = std::numeric_limits<float>::max();
        flood(reach, to, 16, [&](const Position& p) {
            const float d = gap(p, to);
            // On the side it comes from, and not on top of somebody.
            const float score = std::abs(d - 13.0f) * 4.0f + (from.map_id == to.map_id ? gap(p, from) - gap(to, from) : 0.0f);
            if (score < best && !enemy_within(p, 9.0f)) {
                best = score;
                land = p;
            }
            return false;
        });
        service<IVisibility>().relocate(me(), land);
        step(50);
        step(250);
        note_posts();
        return walk_to(to, range);
    }

    void note_posts() {
        for (const auto& post : posts_) {
            if (gap(post, me().position) > 45.0f) continue;
            if (std::none_of(known_posts_.begin(), known_posts_.end(), [&](const Position& p) { return gap(p, post) < 1.0f; })) {
                known_posts_.push_back(post);
            }
        }
    }

    // ------------------------------------------------------ creatures ---

    bool hostile(const Creature& creature) {
        const auto* info = creatures().info(creature.entry);
        return info && combat().can_attack(me(), creature) && !has_extra_flag(*info, CreatureFlagExtra::critter);
    }
    bool alive(const Creature& creature) { return !creatures().is_corpse(creature.guid()) && stats().is_alive(creature); }

    template <class Fn>
    void around(const Position& at, float radius, Fn fn) {
        for (Entity* entity : service<IVisibility>().entities_near(at, radius)) {
            if (auto* creature = dynamic_cast<Creature*>(entity)) fn(*creature);
        }
    }

    bool aggressive(const Creature& creature) {
        const auto* info = creatures().info(creature.entry);
        return info && info->template_faction != static_cast<std::uint8_t>(CreatureFactionCode::neutral_passive) &&
               info->template_faction != static_cast<std::uint8_t>(CreatureFactionCode::neutral_defensive);
    }

    bool enemy_within(const Position& at, float radius) {
        bool found = false;
        around(at, radius, [&](Creature& c) { found = found || (alive(c) && hostile(c) && aggressive(c)); });
        return found;
    }

    std::vector<Creature*> attackers() {
        std::vector<Creature*> out;
        around(me().position, 25.0f, [&](Creature& c) {
            if (!alive(c) || creatures().is_evading(c)) return;
            if (combat().victim_of(c) == guid_ || combat().threat(c, guid_) > 0.0f) out.push_back(&c);
        });
        std::sort(out.begin(), out.end(), [&](const Creature* a, const Creature* b) {
            return std::tuple(stats().health(*a), a->guid().raw) < std::tuple(stats().health(*b), b->guid().raw);
        });
        return out;
    }

    // The strongest it dares to look for: at the start two levels are a lot.
    int daring() { return level() + (level() < 10 ? 1 : 2); }

    // Somebody of these entries to attack: near, alone and not too strong.
    Creature* pick_prey(const std::set<std::uint32_t>& wanted, float radius) {
        Creature* best = nullptr;
        float best_score = std::numeric_limits<float>::max();
        around(me().position, radius, [&](Creature& c) {
            if (!wanted.contains(c.entry) || !alive(c) || !hostile(c) || creatures().is_evading(c) || c.level > daring()) return;
            if (const auto it = avoid_.find(c.guid().raw); it != avoid_.end() && it->second > world().now_ms()) return;
            float score = gap(me().position, c.position);
            around(c.position, 8.5f, [&](Creature& other) {
                if (&other != &c && alive(other) && hostile(other) && aggressive(other)) score += other.level > level() + 2 ? 60.0f : 14.0f;
            });
            score += 4.0f * static_cast<float>(std::max(0, c.level - level()));
            if (score < best_score) {
                best_score = score;
                best = &c;
            }
        });
        return best;
    }

    // -------------------------------------------------------- fighting ---

    struct Known {
        const spells::SpellTemplate* spell = nullptr;
        double damage = 0;    // at this level and with this gear
        double over_time = 0;
        double healing = 0;
        double shield = 0;
        bool buff = false;
        bool defensive = false;
        bool finisher = false;
        bool builder = false;
        bool energizes = false;
    };

    double points(const spells::SpellTemplate& spell, const spells::SpellEffect& e) {
        const auto derived = stats().derived(me());
        const int levels = std::max(0, std::min(level(), static_cast<int>(spell.max_level)) - 1);
        double value = e.base_points + e.die_sides / 2.0 + e.points_per_level * levels;
        value += e.ap_coef * stats().stat(me(), Stat::strength);
        value += e.sp_coef * (stats().stat(me(), Stat::intellect) + derived.spell_power);
        value += e.attack_power_coef * (options_.class_id == 3 ? derived.ranged_attack_power : derived.attack_power);
        return value;
    }

    void study_spells() {
        known_.clear();
        const auto* knowledge = me().get<spells::SpellKnowledge>();
        if (!knowledge) return;
        std::vector<std::uint32_t> ids;
        for (const auto& [id, source] : knowledge->known) ids.push_back(id);
        for (std::size_t r = 0; r < spells::kTalentRows; ++r) {
            if (knowledge->talents[r] < 0) continue;
            if (const auto* t = spells().book().talent(me().class_id, static_cast<std::uint8_t>(r), static_cast<std::uint8_t>(knowledge->talents[r]))) {
                ids.push_back(t->spell_id);
            }
        }
        for (const auto id : ids) {
            const auto* spell = spells().book().find(id);
            if (!spell || spell->has(spells::attr_passive) || spell->requires_stealth || spell->requires_behind) continue;
            Known k;
            k.spell = spell;
            bool unwanted = false;
            for (const auto& e : spell->effects) {
                using spells::AuraType;
                using spells::EffectType;
                const double value = points(*spell, e);
                const bool on_enemy = spell->target_type == spells::TargetType::enemy || spell->target_type == spells::TargetType::point || spell->is_negative();
                const double of_health = e.pct_of_max_health ? value / 100.0 * stats().max_health(me()) : value;
                switch (e.type) {
                    case EffectType::school_damage:
                    case EffectType::weapon_damage: k.damage += value; break;
                    case EffectType::heal: k.healing += of_health; break;
                    case EffectType::add_secondary: k.builder = true; break;
                    case EffectType::spend_secondary: k.finisher = true; break;
                    case EffectType::energize: k.energizes = true; break;
                    case EffectType::resurrect:
                    case EffectType::taunt:
                    case EffectType::leap: unwanted = true; break;
                    case EffectType::apply_aura:
                        switch (e.aura) {
                            case AuraType::periodic_damage:
                            case AuraType::periodic_leech:
                                if (e.period_ms > 0) k.over_time += value * spell->duration_ms / e.period_ms;
                                break;
                            case AuraType::periodic_heal:
                                if (e.period_ms > 0) k.healing += of_health * spell->duration_ms / e.period_ms;
                                break;
                            case AuraType::absorb: k.shield += of_health; break;
                            case AuraType::mod_damage_taken_pct:
                                if (!on_enemy && value < 0) k.defensive = true;
                                break;
                            case AuraType::mod_stat:
                            case AuraType::mod_stat_pct:
                            case AuraType::mod_armor_pct:
                            case AuraType::mod_attack_power:
                            case AuraType::mod_spell_power:
                            case AuraType::mod_crit_pct:
                            case AuraType::mod_haste_pct:
                            case AuraType::mod_max_health:
                            case AuraType::mod_damage_done_pct:
                            case AuraType::proc_trigger_spell:
                            case AuraType::damage_reflect_flat:
                                if (!on_enemy) k.buff = true;
                                break;
                            case AuraType::stealth:
                            case AuraType::invisibility:
                            case AuraType::school_immunity:
                            case AuraType::fear: unwanted = true; break;  // it brings more enemies, or it stops the fight
                            default: break;
                        }
                        break;
                    default: break;
                }
            }
            if (!unwanted) known_.push_back(k);
        }
        pull_range_ = 0.0f;
        if (options_.class_id == 3) pull_range_ = 9.0f;
        if (options_.class_id >= 5 && options_.class_id <= 9) {
            double best = 0;
            for (const auto& k : known_) {
                if (k.spell->target_type == spells::TargetType::enemy && k.spell->range > 5.0f && k.damage > best) {
                    best = k.damage;
                    pull_range_ = k.spell->range - 1.0f;
                }
            }
        }
    }

    bool ready(const Known& k) {
        const auto now = world().now_ms();
        const auto& spell = *k.spell;
        if (const auto it = not_before_.find(spell.spell_id); it != not_before_.end() && it->second > now) return false;
        if (const auto* cast = me().get<spells::CastState>()) {
            if (const auto it = cast->cooldowns.find(spell.spell_id); it != cast->cooldowns.end() && it->second > now) return false;
            if (const auto it = cast->category_cooldowns.find(spell.category_id); spell.category_id && it != cast->category_cooldowns.end() && it->second > now) return false;
            if (cast->secondary < spell.secondary_cost || (k.finisher && cast->secondary < 3)) return false;
        }
        const auto cost = spell.power_cost + stats().max_power(me()) * spell.power_cost_pct / 100;
        return cost == 0 || (spell.power_type == stats().power_type(me()) && stats().power(me()) >= cost);
    }

    bool cast(const Known& k, const Entity& target) {
        last_failure_.reset();
        const Position at = target.position;
        client_.send(Opcode::CMSG_CAST_SPELL, [&](ByteBuffer& b) {
            b.write_u32(++cast_id_);
            b.write_u32(k.spell->spell_id);
            b.write_u64(target.guid().raw);
            b.write_f32(at.x);
            b.write_f32(at.y);
        });
        step(50);
        return !last_failure_;
    }

    bool on_gcd() {
        const auto* cast = me().get<spells::CastState>();
        return cast && (cast->casting || cast->gcd_until > world().now_ms());
    }

    // The long ones, before looking for trouble; in a fight, only when they are cheap.
    void keep_buffs() {
        for (const auto& k : known_) {
            if (!k.buff || k.damage > 0 || k.over_time > 0) continue;
            const auto& spell = *k.spell;
            if (spell.duration_ms != 0 && spell.duration_ms < 60'000) continue;
            if (spells().has_aura(me(), spell.spell_id) || !ready(k)) continue;
            if (!spell.exclusive_group.empty()) {  // only the best of its kind
                const bool better = std::any_of(known_.begin(), known_.end(), [&](const Known& other) {
                    return other.buff && other.spell->exclusive_group == spell.exclusive_group && other.spell->spell_id > spell.spell_id &&
                           (other.spell->duration_ms == 0 || other.spell->duration_ms >= 60'000);
                });
                if (better) continue;
            }
            while (on_gcd() && !dead()) step(100);
            cast(k, me());
            if (last_failure_) not_before_[spell.spell_id] = world().now_ms() + 60'000;
            while (on_gcd() && !dead()) step(100);
        }
    }

    const Known* choose_spell(const Entity& target, float distance, std::size_t enemies) {
        const Known* best = nullptr;
        double best_score = 0;
        const float hp = health();
        const double max_health = stats().max_health(me());
        const auto target_health = static_cast<double>(stats().health(target));
        const auto* cast_state = me().get<spells::CastState>();
        const int secondary = cast_state ? cast_state->secondary : 0;
        for (const auto& k : known_) {
            const auto& spell = *k.spell;
            if (!ready(k)) continue;
            const double seconds = std::max({spell.cast_time_ms, spell.gcd_ms, 1000u}) / 1000.0;
            double score = 0;
            const bool offensive = spell.target_type == spells::TargetType::enemy || spell.target_type == spells::TargetType::point;
            if (offensive && (distance > spell.range || distance < spell.min_range)) continue;
            if (hp < 0.55f && k.healing > 0 && !offensive) score = 1e6 + std::min(k.healing, (1.0 - hp) * max_health) / seconds;
            if (hp < 0.80f && k.shield > 0 && !spells().has_aura(me(), spell.spell_id)) score = std::max(score, 9e5 + k.shield);
            if ((hp < 0.50f || enemies > 1) && k.defensive && !spells().has_aura(me(), spell.spell_id)) score = std::max(score, 8e5);
            if (score == 0 && (k.damage > 0 || k.over_time > 0)) {
                double damage = k.damage;
                if (!offensive && distance > 2.0f) continue;  // round about itself
                if (k.over_time > 0 && !spells().has_aura(target, spell.spell_id) && target_health > k.over_time) damage += k.over_time * 0.9;
                if (k.finisher) damage *= secondary;
                if (k.builder) damage *= 1.25;
                const bool area = std::any_of(spell.effects.begin(), spell.effects.end(), [](const spells::SpellEffect& e) { return e.radius > 0; });
                if (area && enemies > 1) damage *= static_cast<double>(std::min<std::size_t>(enemies, 3));
                score = std::min(damage, target_health * 1.5) / seconds;
            }
            if (score == 0 && offensive && k.energizes && distance > 3.0f) score = 1;  // a charge
            if (score == 0 && !offensive && (k.energizes || k.buff) && spell.duration_ms < 60'000 && spell.cooldown_ms > 0 &&
                !spells().has_aura(me(), spell.spell_id)) {
                score = 5e5;  // short and with a cooldown: this is the moment
            }
            if (score > best_score) {
                best_score = score;
                best = &k;
            }
        }
        return best;
    }

    void select_and_attack(const Entity& target, bool ranged) {
        if (combat().victim_of(me()) == target.guid()) return;
        client_.send(Opcode::CMSG_SET_SELECTION, [&](ByteBuffer& b) { b.write_u64(target.guid().raw); });
        client_.send(Opcode::CMSG_ATTACK_START, [&](ByteBuffer& b) {
            b.write_u64(target.guid().raw);
            b.write_u8(ranged ? 1 : 0);
        });
    }

    // Fights until nobody is left. False if it died or the enemy got away.
    bool fight(ObjectGuid first) {
        ObjectGuid current = first;
        const auto began = world().now_ms();
        std::uint64_t last_hit = began;
        std::uint32_t last_health = 0;
        while (true) {
            if (dead()) return false;
            const auto now = world().now_ms();
            const auto enemies = attackers();
            enemies_now_ = enemies.size();
            Creature* target = world().find_creature(current);
            if (!target || !alive(*target) || creatures().is_evading(*target)) {
                if (enemies.empty()) return target == nullptr || !alive(*target);
                target = enemies.front();
                current = target->guid();
                last_hit = now;
            }
            const auto target_health = stats().health(*target);
            if (target_health != last_health) {
                last_health = target_health;
                last_hit = now;
            }
            if (now - last_hit > 45'000 || now - began > 600'000) {
                trace("cannot hurt " + name_of(target->entry));
                avoid_[target->guid().raw] = now + 1'800'000;
                client_.send(Opcode::CMSG_ATTACK_STOP);
                step(100);
                return false;
            }
            const float distance = service<IVisibility>().distance(me(), *target);
            const bool ranged = options_.class_id == 3 && inventory().equipped_item(me(), 16) != 0;
            select_and_attack(*target, ranged);
            if (!on_gcd()) {
                if (const auto* k = choose_spell(*target, distance, enemies.size())) {
                    const bool offensive = k->spell->target_type == spells::TargetType::enemy || k->spell->target_type == spells::TargetType::point;
                    cast(*k, offensive ? static_cast<const Entity&>(*target) : static_cast<const Entity&>(me()));
                    continue;
                }
            }
            const auto* casting = me().get<spells::CastState>();
            // Out of mana, whoever fights from afar comes closer to use the staff.
            const float reach = ranged ? 9.0f : (pull_range_ > 0 && (power() > 0.12f)) ? pull_range_ : 0.6f;
            if (distance > reach && !(casting && casting->casting)) {
                const Position there = target->position;
                const Position before = me().position;
                if (straight(before, there)) move_input(direction_to(before, there));
                else if (!walk_to(there, reach + 0.8f, false)) step(100);
                continue;
            }
            step(100);
        }
    }

    bool straight(const Position& from, const Position& to) {
        const float length = gap(from, to);
        const int samples = std::max(1, static_cast<int>(length / 0.4f));
        for (int i = 1; i <= samples; ++i) {
            const float t = static_cast<float>(i) / static_cast<float>(samples);
            const float x = from.x + (to.x - from.x) * t, y = from.y + (to.y - from.y) * t;
            for (const float dx : {-0.35f, 0.35f}) {
                if (!terrain().is_walkable(from.map_id, x + dx, y)) return false;
            }
        }
        return true;
    }

    // Whatever has just jumped on it. True if it is alive and in peace.
    bool defend() {
        for (int i = 0; i < 20 && !dead(); ++i) {
            const auto enemies = attackers();
            if (enemies.empty()) break;
            fight(enemies.front()->guid());
            if (!dead()) loot_around();
        }
        return !dead();
    }

    void rest() {
        bool sitting = false;
        while (!dead() && (health() < 0.85f || (uses_mana() && power() < 0.75f))) {
            if (!attackers().empty()) {
                defend();
                sitting = false;
                continue;
            }
            if (!combat().in_combat(me()) && !sitting) {
                // First what heals for mana that will come back anyway.
                const Known* healing = nullptr;
                for (const auto& k : known_) {
                    if (k.healing > 0 && k.damage == 0 && health() < 0.7f && power() > 0.5f && uses_mana() && ready(k) &&
                        k.spell->target_type != spells::TargetType::enemy && (!healing || k.healing > healing->healing)) healing = &k;
                }
                if (healing && !on_gcd()) {
                    cast(*healing, me());
                    while (on_gcd() && !dead()) step(100);
                    continue;
                }
                client_.send(Opcode::CMSG_STAND_STATE_CHANGE, [](ByteBuffer& b) { b.write_u8(1); });
                sitting = true;
            }
            step(500);
        }
    }

    bool engage(Creature& prey) {
        const auto guid = prey.guid();
        rest();
        if (dead()) return false;
        keep_buffs();
        if (!attackers().empty() || dead()) return defend();
        Creature* target = world().find_creature(guid);
        if (!target || !alive(*target)) return true;
        const float range = std::max(1.5f, pull_range_ + 0.7f);
        if (!walk_to(target->position, range)) {
            if (dead()) return false;
            if (!attackers().empty()) return defend();
            avoid_[guid.raw] = world().now_ms() + 600'000;
            return true;
        }
        const std::string prey_name = name_of(target->entry) + " " + std::to_string(target->level);
        const auto began = world().now_ms();
        const float before = health();
        fight(guid);
        trace("  fought " + prey_name + " in " + std::to_string((world().now_ms() - began) / 1000) + " s from hp" +
              std::to_string(static_cast<int>(before * 100)) + ", power " + std::to_string(static_cast<int>(power() * 100)));
        if (dead()) return false;
        defend();
        if (dead()) return false;
        loot_around();
        return true;
    }

    // ------------------------------------------------- loot and gear ---

    void loot_around() {
        std::vector<ObjectGuid> corpses;
        around(me().position, 16.0f, [&](Creature& c) {
            if (creatures().is_corpse(c.guid()) && service<ILoot>().is_lootable_by(c.guid(), me()) && !looted_.contains(c.guid().raw)) {
                corpses.push_back(c.guid());
            }
        });
        for (const auto guid : corpses) {
            Creature* corpse = world().find_creature(guid);
            if (!corpse || dead()) continue;
            if (!walk_to(corpse->position, 1.5f)) {
                if (!attackers().empty()) return;
                continue;
            }
            looted_.insert(guid.raw);
            loot_id_ = 0;
            client_.send(Opcode::CMSG_LOOT, [&](ByteBuffer& b) { b.write_u64(guid.raw); });
            step(50);
            if (loot_id_ == 0) continue;
            const auto id = loot_id_;
            client_.send(Opcode::CMSG_AUTOLOOT_ALL, [&](ByteBuffer& b) { b.write_u32(id); });
            step(50);
            client_.send(Opcode::CMSG_LOOT_RELEASE, [&](ByteBuffer& b) { b.write_u32(id); });
            step(50);
        }
        wear_the_best();
    }

    double worth(std::uint32_t item_id) {
        const auto* info = items().info(item_id);
        if (!info) return 0;
        const auto bonus = items().stat_bonuses(item_id);
        const int klass = options_.class_id;
        const bool caster = klass >= 5 && klass <= 9;
        const std::array<double, 5> weights = caster           ? std::array<double, 5>{0.1, 0.1, 1.2, 2.0, 0.8}
                                              : klass == 3 || klass == 4 || klass == 10 ? std::array<double, 5>{0.7, 2.0, 1.2, 0.1, 0.2}
                                                               : std::array<double, 5>{2.0, 0.8, 1.2, 0.1, 0.2};
        double value = 0;
        for (std::size_t i = 0; i < 5; ++i) value += weights[i] * bonus.primary[i];
        value += bonus.armor * 0.04 + bonus.max_health * 0.12 + bonus.block_value * 0.2;
        value += caster ? bonus.spell_power * 1.4 + bonus.mana_per_5 : bonus.attack_power * 0.9 + (klass == 3 ? bonus.ranged_attack_power * 0.9 : 0.0);
        for (const auto rating : bonus.ratings) value += rating * 0.8;
        if (info->weapon_speed_ms > 0) {
            const double dps = (info->damage_min + info->damage_max) * 500.0 / info->weapon_speed_ms;
            const bool bow = info->inventory_type == 18 || info->inventory_type == 19;
            value += dps * (klass == 3 ? (bow ? 6.0 : 0.6) : caster ? 0.8 : bow ? 0.2 : 6.0);
        }
        return value;
    }

    std::uint32_t worn(std::uint8_t slot) { return inventory().equipped_item(me(), slot); }

    // What wearing it would change; `slot` gets where it would go.
    double gain(std::uint32_t item_id) {
        const auto* info = items().info(item_id);
        if (!info || info->inventory_type == 0 || !items().can_use(me(), item_id) || info->required_level > level()) return 0;
        if (info->inventory_type == 20) {
            for (std::uint8_t slot = s10::kBagSlotStart; slot < s10::kBagSlotStart + s10::kBagSlotCount; ++slot) {
                if (worn(slot) == 0) return 1;
            }
            return 0;
        }
        const auto& rules = inventory().rules();
        double best = -1e9;
        for (std::uint8_t slot = 0; slot < s10::kEquipmentSlotCount; ++slot) {
            if (!rules.accepts(slot, info->inventory_type)) continue;
            if (slot == s10::kSlotOffHand && info->inventory_type == rules.one_hand_type) continue;  // one weapon is enough
            double before = worth(worn(slot));
            const auto* main = items().info(worn(s10::kSlotMainHand));
            if (info->inventory_type == rules.two_hand_type) before += worth(worn(s10::kSlotOffHand));
            if (slot == s10::kSlotOffHand && main && main->inventory_type == rules.two_hand_type) before += worth(worn(s10::kSlotMainHand));
            best = std::max(best, worth(item_id) - before);
        }
        return best;
    }

    void wear_the_best() {
        for (int tries = 0; tries < 12; ++tries) {
            const auto* state = me().get<s10::InventoryState>();
            if (!state) return;
            double best = 0.05;
            s10::SlotKey from;
            std::uint64_t guid = 0;
            std::uint32_t id = 0;
            for (const auto& [key, stack] : state->slots) {
                if (key.container == 0 && key.slot < s10::kBackpackStart) continue;
                if (refused_.contains({stack.item_id, level()})) continue;
                const double value = gain(stack.item_id);
                if (value > best) {
                    best = value;
                    from = key;
                    guid = stack.guid;
                    id = stack.item_id;
                }
            }
            if (guid == 0) return;
            client_.send(Opcode::CMSG_EQUIP_ITEM, [&](ByteBuffer& b) {
                b.write_u32(++request_);
                b.write_u8(from.container);
                b.write_u8(from.slot);
                b.write_u64(guid);
            });
            step(50);
            const auto& now = me().get<s10::InventoryState>()->slots;
            const bool on = std::any_of(now.begin(), now.end(), [&](const auto& entry) {
                return entry.second.guid == guid && entry.first.container == 0 && entry.first.slot < s10::kBackpackStart;
            });
            if (!on) refused_.insert({id, level()});  // in combat, or not for it
        }
    }

    // ----------------------------------------------------------- town ---

    // Who lives around the start: nobody much stronger should be close.
    void census() {
        std::map<int, std::map<std::string, int>> rings;
        const Position start = me().position;
        world().for_each_creature([&](Creature& c) {
            const float far = gap(start, c.position);
            if (far > 300.0f || !hostile(c) || !aggressive(c)) return;
            ++rings[static_cast<int>(far / 50.0f) * 50][name_of(c.entry) + " " + std::to_string(c.level)];
        });
        for (const auto& [far, who] : rings) {
            std::string text = "census " + std::to_string(far) + ": ";
            for (const auto& [name, times] : who) text += name + " x" + std::to_string(times) + ", ";
            trace(text);
        }
    }

    void find_npcs() {
        for (const auto entry : creatures().entries()) {
            const auto* info = creatures().info(entry);
            if (!info || info->npc_flags == 0) continue;
            const auto friendly = info->template_faction == static_cast<std::uint8_t>(me().faction) ||
                                  info->template_faction == static_cast<std::uint8_t>(CreatureFactionCode::neutral_passive) ||
                                  info->template_faction == static_cast<std::uint8_t>(CreatureFactionCode::neutral_defensive);
            if (!friendly) continue;
            const auto at = creatures().spawn_positions(entry);
            if (at.empty()) continue;
            if (has_flag(*info, NpcFlag::flight_master)) posts_.insert(posts_.end(), at.begin(), at.end());
            if (has_flag(*info, NpcFlag::vendor)) vendors_.push_back(entry);
            if (has_flag(*info, NpcFlag::repair)) smiths_.push_back(entry);
            if (has_flag(*info, NpcFlag::trainer) && info->trainer_id != 0 && spells().book().trainer(info->trainer_id, me().class_id)) {
                trainers_.push_back(entry);
            }
        }
        // Open sea, where nobody lives: it waits there while the time of a way goes by.
        for (const auto& region : terrain().regions(0)) {
            if (region.land) continue;
            const Position at{0, region.center_x, region.center_y, Facing::south};
            bool lonely = true;
            around(at, 60.0f, [&](Creature&) { lonely = false; });
            if (lonely && terrain().is_walkable(0, at.x, at.y)) away_ = at;
        }
        note_posts();
        if (trainers_.empty()) note("no hay instructor de su clase en el mundo");
        study_spells();
        wear_the_best();
    }

    std::vector<std::uint32_t> lessons() {
        std::vector<std::uint32_t> out;
        std::uint64_t money = service<IMoney>().money(me());
        std::set<std::uint32_t> seen;
        for (const auto entry : trainers_) {
            const auto* trainer = spells().book().trainer(creatures().info(entry)->trainer_id, me().class_id);
            for (const auto& s : trainer->spells) {
                if (s.required_level > level() || !seen.insert(s.spell_id).second || spells().knows_spell(me(), s.spell_id)) continue;
                if (s.cost_copper > money) continue;
                money -= s.cost_copper;
                out.push_back(s.spell_id);
            }
        }
        return out;
    }

    bool worn_out() {
        for (std::uint8_t slot = 0; slot < s10::kEquipmentSlotCount; ++slot) {
            const auto* instance = items().instance(me(), inventory().equipped_item_guid(me(), slot));
            if (instance && instance->max_durability > 0 && instance->durability * 4 < instance->max_durability) return true;
        }
        return false;
    }

    bool needs_town() {
        const auto now = world().now_ms();
        if (now < next_town_ms_) return false;
        if (inventory().free_slots(me()) < 4 || worn_out()) return true;
        return level() >= last_lesson_level_ + 2 && !lessons().empty();
    }

    std::optional<std::pair<std::uint32_t, Position>> nearest_of(const std::vector<std::uint32_t>& entries) {
        std::optional<std::pair<std::uint32_t, Position>> best;
        double best_time = std::numeric_limits<double>::max();
        for (const auto entry : entries) {
            for (const auto& at : positions(entry)) {
                const double time = way_seconds(me().position, at);
                if (time < best_time) {
                    best_time = time;
                    best = std::pair(entry, at);
                }
            }
        }
        return best;
    }

    const std::vector<Position>& positions(std::uint32_t entry) {
        const auto [it, fresh] = positions_.try_emplace(entry);
        if (fresh) it->second = creatures().spawn_positions(entry);
        return it->second;
    }

    // Goes to an NPC and stands within reach of it. nullptr if it cannot.
    Creature* go_to_npc(std::uint32_t entry) {
        const auto& places = positions(entry);
        if (places.empty()) return nullptr;
        const auto at = *std::min_element(places.begin(), places.end(), [&](const Position& a, const Position& b) {
            return gap(a, me().position) < gap(b, me().position);
        });
        for (int tries = 0; tries < 12 && !dead(); ++tries) {
            Creature* npc = find_near(entry, 50.0f);
            if (npc && gap(npc->position, me().position) <= 2.6f) return npc;
            const Position goal = npc ? npc->position : at;
            if (!travel(goal, 2.2f)) {
                if (!defend()) return nullptr;
                rest();
                if (tries > 8) break;
                continue;
            }
            if (!find_near(entry, 50.0f)) step(5'000);  // killed by somebody: it comes back
        }
        Creature* npc = find_near(entry, 6.0f);
        return npc && gap(npc->position, me().position) <= 3.2f ? npc : nullptr;
    }

    Creature* find_near(std::uint32_t entry, float radius) {
        Creature* best = nullptr;
        around(me().position, radius, [&](Creature& c) {
            if (c.entry == entry && alive(c) && (!best || gap(c.position, me().position) < gap(best->position, me().position))) best = &c;
        });
        return best;
    }

    void visit_town() {
        next_town_ms_ = world().now_ms() + 20 * 60'000;
        trace("town: free " + std::to_string(inventory().free_slots(me())) + ", money " + std::to_string(service<IMoney>().money(me())));
        const bool to_learn = level() >= last_lesson_level_ + 2 && !lessons().empty();
        const auto smith = nearest_of(smiths_.empty() ? vendors_ : smiths_);
        if (smith) {
            if (Creature* npc = go_to_npc(smith->first)) trade(*npc);
            if (dead()) return;
        }
        if (to_learn) {
            if (const auto trainer = nearest_of(trainers_)) {
                if (Creature* npc = go_to_npc(trainer->first)) learn(*npc);
            }
            if (dead()) return;
        }
        choose_talents();
        study_spells();
    }

    void learn(Creature& trainer) {
        last_lesson_level_ = level();
        client_.send(Opcode::CMSG_TRAINER_LIST, [&](ByteBuffer& b) { b.write_u64(trainer.guid().raw); });
        for (const auto spell : lessons()) {
            client_.send(Opcode::CMSG_TRAINER_BUY_SPELL, [&](ByteBuffer& b) {
                b.write_u64(trainer.guid().raw);
                b.write_u32(spell);
            });
            step(50);
            if (!spells().knows_spell(me(), spell)) note("el instructor " + name_of(trainer.entry) + " no enseña " + std::to_string(spell));
        }
    }

    void choose_talents() {
        const auto* knowledge = me().get<spells::SpellKnowledge>();
        if (!knowledge || !service<IZones>().is_rest_area(me().position)) return;
        for (std::uint8_t r = 0; r < spells().unlocked_talent_rows(me()); ++r) {
            if (knowledge->talents[r] >= 0) continue;
            pass(knowledge->talent_changed_at ? 31 : 6);
            const auto column = static_cast<std::uint8_t>((options_.seed + r) % spells::kTalentColumns);
            client_.send(Opcode::CMSG_LEARN_TALENT, [&](ByteBuffer& b) {
                b.write_u8(r);
                b.write_u8(column);
            });
            step(50);
        }
    }

    bool needed_by_a_quest(std::uint32_t item_id) {
        for (const auto& entry : quests().progress(me()).log) {
            const auto* quest = quests().catalog().find(entry.quest_id);
            for (const auto& o : quest->objectives) {
                if (o.type == ObjectiveType::collect && o.target == item_id) return true;
            }
        }
        return false;
    }

    void trade(Creature& npc) {
        const auto vendor = npc.guid().raw;
        client_.send(Opcode::CMSG_REPAIR_ITEM, [&](ByteBuffer& b) {
            b.write_u32(++request_);
            b.write_u64(vendor);
            b.write_u64(0);
        });
        step(50);
        std::map<std::uint32_t, std::uint32_t> loose;
        for (const auto& [key, stack] : me().get<s10::InventoryState>()->slots) {
            if (key.container != 0 || key.slot >= s10::kBackpackStart) loose[stack.item_id] += stack.count;
        }
        for (const auto& [id, count] : loose) {
            const auto* info = items().info(id);
            if (!info || info->sell_price == 0 || needed_by_a_quest(id)) continue;
            if (info->required_level > level() && info->required_level <= level() + 4 && info->inventory_type != 0) continue;  // soon
            client_.send(Opcode::CMSG_SELL_ITEM, [&](ByteBuffer& b) {
                b.write_u32(++request_);
                b.write_u64(vendor);
                b.write_u32(id);
                b.write_u32(count);
            });
            step(50);
        }
        offers_.clear();
        client_.send(Opcode::CMSG_LIST_INVENTORY, [&](ByteBuffer& b) { b.write_u64(vendor); });
        step(50);
        for (const auto& offer : std::vector<Offer>(offers_)) {
            const auto money = service<IMoney>().money(me());
            if (offer.price == 0 || offer.batch != 1 || offer.stock == 0 || offer.price * 2ull > money) continue;
            if (gain(offer.item) < 1.0) continue;
            client_.send(Opcode::CMSG_BUY_ITEM, [&](ByteBuffer& b) {
                b.write_u32(++request_);
                b.write_u64(vendor);
                b.write_u32(offer.item);
                b.write_u32(1);
                b.write_u64(offer.price);
            });
            step(50);
            wear_the_best();
        }
    }

    // ---------------------------------------------------------- story ---

    bool for_me(const QuestTemplate& quest) {
        auto in = [](const std::vector<std::uint8_t>& list, std::uint8_t value) {
            return list.empty() || std::find(list.begin(), list.end(), value) != list.end();
        };
        return quest.enabled && (quest.side == Faction::none || quest.side == me().faction) && in(quest.allowed_races, me().race_id) &&
               in(quest.allowed_classes, me().class_id);
    }

    // The main story: the prologue of the race, the chain that goes through the
    // zones and the end, back from their last quests.
    void find_story() {
        const std::uint32_t side = me().faction == Faction::seal ? 0 : 1;
        std::vector<std::uint32_t> open{10011u + 100u * options_.race, 24009u + 100u * side};
        for (const auto* quest : quests().catalog().all()) {
            if (!quest->enabled) report_.problems.push_back({quest->id, false, "el servidor la desactiva al validarla"});
            const bool last_part = (quest->id >= 23600 && quest->id < 23700) || (quest->id >= 30800 && quest->id < 30900);
            if (last_part && quest->repeat == s16::RepeatKind::none) open.push_back(quest->id);
        }
        while (!open.empty()) {
            const auto id = open.back();
            open.pop_back();
            const auto* quest = quests().catalog().find(id);
            if (!quest || !for_me(*quest) || !story_.insert(id).second) continue;
            if (quest->prev_quest_id != 0) open.push_back(quest->prev_quest_id);
            for (const auto* other : quests().catalog().all()) {
                if (other->next_quest_id == id) open.push_back(other->id);
            }
        }
        report_.story_total = static_cast<int>(story_.size());
    }

    bool rewarded(std::uint32_t quest) { return quests().is_quest_complete(me(), quest); }

    bool finished() {
        if (level() < options_.until_level) return false;
        if (options_.until_level < 60 || !options_.story) return true;
        return std::all_of(story_.begin(), story_.end(), [&](std::uint32_t id) { return rewarded(id) || given_up_[id] >= 3; });
    }

    // Of a dilemma, only the branch asked for.
    bool other_branch(const QuestTemplate& quest) {
        if (quest.exclusive_group == 0 || !for_me(quest)) return false;
        std::vector<std::uint32_t> group;
        for (const auto* other : quests().catalog().all()) {
            if (other->exclusive_group == quest.exclusive_group && for_me(*other)) group.push_back(other->id);
        }
        return group[static_cast<std::size_t>(options_.branch) % group.size()] != quest.id;
    }

    // ----------------------------------------------------- decisions ---

    enum class What { turn_in, accept, objective, dungeon };
    struct Goal {
        What what = What::accept;
        const QuestTemplate* quest = nullptr;
        std::size_t objective = 0;
        std::uint32_t dungeon = 0;
        double cost = 0;
    };

    const std::vector<std::uint32_t>& droppers(std::uint32_t item) {
        const auto [it, fresh] = droppers_.try_emplace(item);
        if (fresh) {
            for (const auto entry : creatures().entries()) {
                const auto* info = creatures().info(entry);
                if (info && info->loot_id != 0 && service<ILoot>().can_drop(info->loot_id, item)) it->second.push_back(entry);
            }
        }
        return it->second;
    }

    std::vector<std::uint32_t> prey_of(const s16::QuestObjective& o) {
        if (o.type == ObjectiveType::kill) return {o.target};
        if (o.type == ObjectiveType::collect) return droppers(o.target);
        return {};
    }

    // The way out of the dilemma of every prologue gives what its story asks for.
    bool comes_from_a_quest(std::uint32_t item) {
        const auto& all = quests().catalog().all();
        return std::any_of(all.begin(), all.end(), [&](const QuestTemplate* quest) {
            return for_me(*quest) && !rewarded(quest->id) &&
                   std::any_of(quest->fixed_rewards.begin(), quest->fixed_rewards.end(), [&](const s16::ItemReward& r) { return r.item == item; });
        });
    }

    static std::uint32_t dungeon_of(std::uint32_t entry) { return entry >= 3100 && entry < 3900 ? (entry - 3000) / 100 : 0; }

    double nearest(const std::vector<Position>& places) {
        double best = 1e9;
        for (const auto& at : places) best = std::min(best, way_seconds(me().position, at));
        return best;
    }

    std::optional<Position> place_of(const s16::QuestObjective& o) {
        if (!o.place.empty()) {
            const auto place = terrain().place(o.place);
            return place ? std::optional(Position{place->map_id, place->x, place->y, Facing::south}) : std::nullopt;
        }
        const auto region = terrain().region(0, o.target);
        return region ? std::optional(Position{region->map_id, region->center_x, region->center_y, Facing::south}) : std::nullopt;
    }

    void give_up(const QuestTemplate& quest, const std::string& reason) {
        const int times = ++given_up_[quest.id];
        later_[quest.id] = {level() + (story_.contains(quest.id) ? 1 : 2), world().now_ms() + 60 * 60'000};
        reasons_[quest.id] = reason;
        trace("GIVES UP " + std::to_string(quest.id) + " (" + std::to_string(times) + "): " + reason);
    }

    bool postponed(std::uint32_t quest) {
        if (given_up_[quest] >= 3) return true;
        const auto it = later_.find(quest);
        return it != later_.end() && level() < it->second.first && world().now_ms() < it->second.second;
    }

    bool worth_it(const QuestTemplate& quest) {
        if (story_.contains(quest.id)) return true;
        return level() < 60 && level() <= quest.level_for(static_cast<std::uint8_t>(level())) + 5;
    }

    std::optional<Goal> choose_goal() {
        std::optional<Goal> best;
        auto consider = [&](Goal goal) {
            if (!best || goal.cost < best->cost) best = goal;
        };
        const auto& state = quests().progress(me());
        std::map<std::uint32_t, bool> dungeon_waits;  // some quest of it can still be taken
        for (const auto* quest : quests().catalog().all()) {
            if (!for_me(*quest) || quest->brecha_task || quest->repeat != s16::RepeatKind::none || state.find(quest->id)) continue;
            if (postponed(quest->id) || !worth_it(*quest) || other_branch(*quest)) continue;
            if (quests().can_take(me(), *quest) != QuestResult::QUEST_RESULT_ACCEPTED) continue;
            if (quest->id / 10000 == 3) dungeon_waits[quest->id / 100 % 100] = true;
            const auto& places = positions(quest->starter_npc);
            if (places.empty()) {
                give_up(*quest, "no se puede aceptar: " + name_of(quest->starter_npc) + " no aparece en el mundo");
                given_up_[quest->id] = 3;
                continue;
            }
            consider({What::accept, quest, 0, 0, nearest(places)});
        }
        for (const auto& entry : state.log) {
            const auto* quest = quests().catalog().find(entry.quest_id);
            if (postponed(quest->id)) continue;
            if (entry.status == QuestState::QUEST_COMPLETE) {
                const auto& places = positions(quest->ender_npc);
                if (places.empty()) {
                    give_up(*quest, "no se puede entregar: " + name_of(quest->ender_npc) + " no aparece en el mundo");
                    given_up_[quest->id] = 3;
                    continue;
                }
                consider({What::turn_in, quest, 0, 0, nearest(places)});
                continue;
            }
            for (std::size_t i = 0; i < quest->objectives.size(); ++i) {
                const auto& o = quest->objectives[i];
                if (entry.progress[i] >= o.count) continue;
                double cost = 1e9;
                if (o.type == ObjectiveType::talk) {
                    cost = nearest(positions(o.target));
                } else if (o.type == ObjectiveType::explore) {
                    if (const auto at = place_of(o)) cost = way_seconds(me().position, *at);
                } else {
                    const auto prey = prey_of(o);
                    int lowest = 99;
                    bool elite = false;
                    std::uint32_t dungeon = 0;
                    for (const auto target : prey) {
                        const auto* info = creatures().info(target);
                        if (!info) continue;
                        if (dungeon_of(target) != 0) dungeon = dungeon_of(target);
                        else if (!positions(target).empty()) {
                            cost = std::min(cost, nearest(positions(target)));
                            if (info->min_level < lowest) elite = info->rank == 1 || info->rank == 2;
                            lowest = std::min<int>(lowest, info->min_level);
                        }
                    }
                    if (cost > 1e8 && comes_from_a_quest(o.target)) continue;  // when that one is done
                    if (cost > 1e8 && dungeon != 0) {
                        if (level() < 60 && level() + 1 < quest->quest_level) continue;
                        if (dungeon_waits.contains(dungeon)) continue;  // everything of a dungeon in one visit
                        const auto door = dungeon_door(dungeon);
                        if (door) consider({What::dungeon, quest, i, dungeon, way_seconds(me().position, *door) + 900});
                        else cost = 1e9;
                        if (door) continue;
                    }
                    if (cost < 1e8 && lowest > (elite ? level() - 1 : daring())) continue;  // when it is stronger
                    if (cost < 1e8) cost += 25.0 * std::max(0, lowest - level());
                }
                if (cost > 1e8) {
                    give_up(*quest, "objetivo " + std::to_string(i + 1) + " imposible: nada en el mundo lo cumple");
                    given_up_[quest->id] = 3;
                    break;
                }
                consider({What::objective, quest, i, 0, cost});
            }
        }
        return best;
    }

    void pursue(const Goal& goal) {
        const auto& quest = *goal.quest;
        switch (goal.what) {
            case What::accept: take(quest); break;
            case What::turn_in: turn_in(quest); break;
            case What::dungeon: clear_dungeon(quest, goal.dungeon); break;
            case What::objective: {
                const auto& o = quest.objectives[goal.objective];
                if (o.type == ObjectiveType::talk) talk(quest, o);
                else if (o.type == ObjectiveType::explore) explore(quest, goal.objective);
                else hunt(quest, goal.objective);
                break;
            }
        }
    }

    void hello(const Creature& npc) {
        client_.send(Opcode::CMSG_QUESTGIVER_HELLO, [&](ByteBuffer& b) { b.write_u64(npc.guid().raw); });
        step(50);
    }

    // Nobody dies three times in a row for the same thing.
    bool missed(const QuestTemplate& quest, const std::string& what) {
        if (dead()) {
            if (++deaths_for_[quest.id] % 3 == 0) give_up(quest, what + ": muere al llegar");
        } else {
            give_up(quest, what);
        }
        return false;
    }

    bool take(const QuestTemplate& quest) {
        trace("take " + std::to_string(quest.id) + " " + quest.title);
        Creature* npc = go_to_npc(quest.starter_npc);
        if (!npc) return missed(quest, "no llega hasta " + name_of(quest.starter_npc) + ", que la da");
        const auto guid = npc->guid();
        hello(*npc);
        quest_result_.reset();
        client_.send(Opcode::CMSG_QUESTGIVER_ACCEPT_QUEST, [&](ByteBuffer& b) {
            b.write_u64(guid.raw);
            b.write_u32(quest.id);
        });
        step(50);
        if (quests().has_quest(me(), quest.id)) return true;
        if (quest_result_ == QuestResult::QUEST_RESULT_INVENTORY_FULL) next_town_ms_ = 0;
        give_up(quest, "no se puede aceptar: resultado " + std::to_string(static_cast<int>(quest_result_.value_or(QuestResult::QUEST_RESULT_TOO_FAR))));
        return false;
    }

    bool talk(const QuestTemplate& quest, const s16::QuestObjective& o) {
        trace("talk to " + name_of(o.target) + " for " + std::to_string(quest.id));
        Creature* npc = go_to_npc(o.target);
        if (!npc) return missed(quest, "no llega hasta " + name_of(o.target));
        hello(*npc);
        const auto* entry = quests().progress(me()).find(quest.id);
        for (std::size_t i = 0; entry && i < quest.objectives.size(); ++i) {
            if (quest.objectives[i].type == ObjectiveType::talk && quest.objectives[i].target == o.target && entry->progress[i] == 0) {
                return missed(quest, "hablar con " + name_of(o.target) + " no cuenta");
            }
        }
        return true;
    }

    bool explore(const QuestTemplate& quest, std::size_t index) {
        const auto& o = quest.objectives[index];
        trace("explore " + o.place + " for " + std::to_string(quest.id));
        const auto at = place_of(o);
        for (int tries = 0; tries < 8 && !dead(); ++tries) {
            const auto* entry = quests().progress(me()).find(quest.id);
            if (!entry || entry->progress[index] >= o.count) return true;
            if (!travel(*at, 2.0f)) {
                if (!defend()) break;
                rest();
            }
            step(1000);
        }
        return missed(quest, "no llega a " + o.place);
    }

    bool turn_in(const QuestTemplate& quest) {
        trace("turn in " + std::to_string(quest.id));
        Creature* npc = go_to_npc(quest.ender_npc);
        if (!npc) return missed(quest, "no llega hasta " + name_of(quest.ender_npc) + ", que la recoge");
        const auto guid = npc->guid();
        hello(*npc);
        client_.send(Opcode::CMSG_QUESTGIVER_COMPLETE_QUEST, [&](ByteBuffer& b) {
            b.write_u64(guid.raw);
            b.write_u32(quest.id);
        });
        step(50);
        // The best for it, or the one that sells for more.
        std::uint8_t choice = 0;
        double best = -1;
        for (std::size_t i = 0; i < quest.choice_rewards.size(); ++i) {
            const auto id = quest.choice_rewards[i].item;
            const auto* info = items().info(id);
            const double value = std::max(0.0, gain(id)) * 1000.0 + (info ? info->sell_price : 0);
            if (value > best) {
                best = value;
                choice = static_cast<std::uint8_t>(i);
            }
        }
        quest_result_.reset();
        client_.send(Opcode::CMSG_QUESTGIVER_CHOOSE_REWARD, [&](ByteBuffer& b) {
            b.write_u64(guid.raw);
            b.write_u32(quest.id);
            b.write_u8(choice);
        });
        step(50);
        if (rewarded(quest.id)) {
            wear_the_best();
            return true;
        }
        if (quest_result_ == QuestResult::QUEST_RESULT_INVENTORY_FULL) {
            next_town_ms_ = 0;
            if (inventory().free_slots(me()) < 4) return false;  // sells first and comes back
        }
        give_up(quest, "no se puede entregar: resultado " + std::to_string(static_cast<int>(quest_result_.value_or(QuestResult::QUEST_RESULT_TOO_FAR))));
        return false;
    }

    // Everybody any quest of the log asks for, to use the way.
    std::set<std::uint32_t> wanted_now() {
        std::set<std::uint32_t> wanted;
        for (const auto& entry : quests().progress(me()).log) {
            const auto* quest = quests().catalog().find(entry.quest_id);
            if (entry.status != QuestState::QUEST_INCOMPLETE) continue;
            for (std::size_t i = 0; i < quest->objectives.size(); ++i) {
                if (entry.progress[i] >= quest->objectives[i].count) continue;
                for (const auto target : prey_of(quest->objectives[i])) {
                    const auto* info = creatures().info(target);
                    if (info && info->min_level <= level() + 1 && info->rank == 0) wanted.insert(target);
                }
            }
        }
        return wanted;
    }

    void hunt(const QuestTemplate& quest, std::size_t index) {
        const auto& o = quest.objectives[index];
        const auto prey = prey_of(o);
        const std::set<std::uint32_t> primary(prey.begin(), prey.end());
        trace("hunt " + (prey.empty() ? std::string("?") : name_of(prey.front())) + " for " + std::to_string(quest.id) + " x" + std::to_string(o.count));
        std::vector<Position> places;
        for (const auto entry : prey) places.insert(places.end(), positions(entry).begin(), positions(entry).end());
        std::map<std::size_t, std::uint64_t> seen;
        const auto began = world().now_ms();
        const int start_level = level();
        int fell = 0, killed = 0;
        for (const auto entry : prey) killed -= kills_of_[entry];
        auto kills = [&] {
            int total = killed;
            for (const auto entry : prey) total += kills_of_[entry];
            return total;
        };
        while (true) {
            const auto* entry = quests().progress(me()).find(quest.id);
            if (!entry || entry->progress[index] >= o.count) return;
            if (dead()) {
                come_back();
                if (++fell >= 3) return give_up(quest, "muere 3 veces cazando " + name_of(prey.front()));
                continue;
            }
            if (needs_town() || level() >= start_level + 2) return;  // back to deciding
            if (world().now_ms() - began > kQuestBudgetMs) {
                return give_up(quest, "tras 40 min y " + std::to_string(kills()) + " muertes lleva " + std::to_string(entry->progress[index]) + "/" +
                                          std::to_string(o.count) + " de " + (o.type == ObjectiveType::collect ? "objeto " + std::to_string(o.target) : name_of(o.target)));
            }
            if (!attackers().empty()) {
                defend();
                continue;
            }
            if (me().position.map_id == 0) {
                Creature* target = pick_prey(primary, 45.0f);
                if (!target) target = pick_prey(wanted_now(), 20.0f);
                if (target) {
                    engage(*target);
                    continue;
                }
            }
            // The closest place not looked at since they came back.
            std::optional<std::size_t> next;
            for (std::size_t i = 0; i < places.size(); ++i) {
                if (gap(places[i], me().position) < 30.0f) seen[i] = world().now_ms();
                if (const auto it = seen.find(i); it != seen.end() && world().now_ms() < it->second + 200'000) continue;
                if (!next || gap(places[i], me().position) < gap(places[*next], me().position)) next = i;
            }
            if (!next) {
                step(1000);  // they will come back
                continue;
            }
            seen[*next] = world().now_ms();
            rest();
            travel(places[*next], 12.0f);
        }
    }

    // ------------------------------------------------------- dungeons ---

    std::optional<Position> dungeon_door(std::uint32_t dungeon) {
        const auto place = terrain().place("dungeon_" + std::to_string(dungeon) + (me().faction == Faction::seal ? "_seal" : "_veil"));
        return place ? std::optional(Position{place->map_id, place->x, place->y, Facing::south}) : std::nullopt;
    }

    void clear_dungeon(const QuestTemplate& quest, std::uint32_t dungeon) {
        trace("dungeon " + std::to_string(dungeon));
        const auto door = *dungeon_door(dungeon);
        for (int tries = 0; tries < 6 && gap(me().position, door) > 2.5f; ++tries) {
            if (travel(door, 1.5f)) break;
            if (!defend()) break;
            rest();
        }
        if (dead()) {
            missed(quest, "la puerta de la mazmorra " + std::to_string(dungeon));
            return;
        }
        step(1000);
        client_.send(Opcode::CMSG_DUNGEON_ENTER, [&](ByteBuffer& b) { b.write_u32(dungeon); });
        step(50);
        step(500);
        const auto map = me().position.map_id;
        if (!is_instance_map(map)) return give_up(quest, "no entra en la mazmorra " + std::to_string(dungeon));
        std::set<std::uint64_t> stubborn;
        for (int count = 0; count < 400; ++count) {
            Creature* next = nullptr;
            bool boss = false;
            world().for_each_creature([&](Creature& c) {
                if (c.position.map_id != map || !alive(c) || stubborn.contains(c.guid().raw) || !hostile(c)) return;
                const auto rank = creatures().info(c.entry)->rank;
                // Everybody else first, and then the bosses in order.
                if (!next || std::tuple(rank == 3, c.entry, c.guid().raw) < std::tuple(boss, next->entry, next->guid().raw)) {
                    next = &c;
                    boss = rank == 3;
                }
            });
            if (!next) break;
            const auto guid = next->guid();
            pass(boss ? kDungeonBossSeconds : kDungeonPackSeconds);
            for (int blow = 0; blow < 200; ++blow) {
                next = world().find_creature(guid);
                if (!next || !alive(*next)) break;
                service<IVisibility>().relocate(me(), next->position);
                stats().set_health(me(), stats().max_health(me()));
                combat().deal_damage(me(), *next, 100'000'000, DamageSchool::holy, 0, false, true);
                step(100);
                // Its helpers, that may be what keeps it alive.
                for (Creature* helper : attackers()) combat().deal_damage(me(), *helper, 100'000'000, DamageSchool::holy, 0, false, true);
            }
            next = world().find_creature(guid);
            if (next && alive(*next)) stubborn.insert(guid.raw);
            stats().set_health(me(), stats().max_health(me()));
            loot_around();
            if (inventory().free_slots(me()) < 3) drop_junk();
        }
        for (const auto raw : stubborn) {
            if (Creature* c = world().find_creature(ObjectGuid{raw})) note("mazmorra " + std::to_string(dungeon) + ": no cae " + name_of(c->entry));
        }
        client_.send(Opcode::CMSG_DUNGEON_LEAVE);
        step(50);
        step(500);
        if (is_instance_map(me().position.map_id)) note("no sale de la mazmorra " + std::to_string(dungeon));
        const auto* entry = quests().progress(me()).find(quest.id);
        if (entry && entry->status != QuestState::QUEST_COMPLETE) {
            for (std::size_t i = 0; i < quest.objectives.size(); ++i) {
                if (entry->progress[i] < quest.objectives[i].count && !prey_of(quest.objectives[i]).empty()) {
                    return give_up(quest, "limpia la mazmorra " + std::to_string(dungeon) + " y el objetivo " + std::to_string(i + 1) + " no se cumple");
                }
            }
        }
    }

    // No shop inside: the cheapest goes.
    void drop_junk() {
        for (int i = 0; i < 6; ++i) {
            const auto* state = me().get<s10::InventoryState>();
            s10::SlotKey at;
            s10::ItemStack cheapest;
            std::uint64_t price = std::numeric_limits<std::uint64_t>::max();
            for (const auto& [key, stack] : state->slots) {
                if (key.container == 0 && key.slot < s10::kBackpackStart) continue;
                const auto* info = items().info(stack.item_id);
                if (!info || info->sell_price == 0 || needed_by_a_quest(stack.item_id)) continue;
                if (const auto value = std::uint64_t{info->sell_price} * stack.count; value < price) {
                    price = value;
                    at = key;
                    cheapest = stack;
                }
            }
            if (cheapest.guid == 0) return;
            client_.send(Opcode::CMSG_DESTROY_ITEM, [&](ByteBuffer& b) {
                b.write_u32(++request_);
                b.write_u8(at.container);
                b.write_u8(at.slot);
                b.write_u64(cheapest.guid);
                b.write_u32(cheapest.count);
                b.write_u8(1);
            });
            step(50);
        }
    }

    // ----------------------------------------------- death and nothing ---

    void come_back() {
        const auto& death = service<IDeath>();
        const auto corpse = death.corpse_position(me());
        for (int i = 0; i < 5 && death.death_state(me()) == IDeath::State::corpse; ++i) {
            step(1500);
            client_.send(Opcode::CMSG_REPOP_REQUEST);
            step(50);
        }
        if (dead() && corpse) {
            const double seconds = gap(me().position, *corpse) * kDetour / (kRunSpeed * 1.25);
            for (double t = 0; t < seconds; t += 1.0) step(1000);
            Position at = *corpse;
            // As far from the enemies as the rules allow.
            float best = -1;
            for (int dx = -2; dx <= 2; ++dx) {
                for (int dy = -2; dy <= 2; ++dy) {
                    const Position p{corpse->map_id, corpse->x + static_cast<float>(dx), corpse->y + static_cast<float>(dy), Facing::south};
                    if (!terrain().is_walkable(p.map_id, p.x, p.y)) continue;
                    float closest = 20.0f;
                    around(p, 20.0f, [&](Creature& c) {
                        if (alive(c) && hostile(c)) closest = std::min(closest, gap(c.position, p));
                    });
                    if (closest > best) {
                        best = closest;
                        at = p;
                    }
                }
            }
            service<IVisibility>().relocate(me(), at);
            for (int i = 0; i < 60 && enemy_within(me().position, 8.0f); ++i) step(1000);  // until they go somewhere else
            for (int i = 0; i < 80 && dead(); ++i) {
                client_.send(Opcode::CMSG_RECLAIM_CORPSE);
                step(1000);
            }
        }
        if (dead()) {
            note("no consigue resucitar en su cuerpo");
            service<IDeath>().resurrect(me(), 0.5f);
            step(50);
        }
        if (!attackers().empty() && !defend()) return;
        // Weak and in the middle of them: away first.
        if (enemy_within(me().position, 11.0f)) {
            Reach reach;
            const auto away = flood(reach, me().position, 40, [&](const Position& p) { return !enemy_within(p, 12.0f); }, dangers(me().position));
            if (away) walk_to(Reach::centre(reach, *away, me().position.map_id), 0.8f);
        }
        if (defend()) rest();
    }

    // Nothing to do at this level: whoever gives the most experience around.
    void grind() {
        const auto began = world().now_ms();
        if (idle_since_ms_ == 0) idle_since_ms_ = began;
        const int start_level = level();
        std::set<std::uint32_t> wanted;
        std::optional<Position> camp;
        double best = std::numeric_limits<double>::max();
        std::map<std::uint32_t, bool> good;
        world().for_each_creature([&](Creature& c) {
            if (c.position.map_id != 0 || c.level < level() - 3 || c.level > level() + (level() < 10 ? 0 : 1)) return;
            const auto* info = creatures().info(c.entry);
            if (!info || info->rank != 0 || info->no_xp || !hostile(c)) return;
            wanted.insert(c.entry);
            const double time = way_seconds(me().position, c.position) + 20.0 * std::abs(c.level - level() + 1);
            if (time < best) {
                best = time;
                camp = c.position;
            }
        });
        if (!camp) {
            note("nivel " + std::to_string(level()) + ": no hay criaturas de su nivel");
            pass(600);
            row().grind_minutes += 10;
            if (++empty_grinds_ > 20) throw std::runtime_error("nothing to kill at level " + std::to_string(level()));
            return;
        }
        trace("grind near " + std::to_string(static_cast<int>(camp->x)) + "," + std::to_string(static_cast<int>(camp->y)));
        while (!dead() && level() == start_level && world().now_ms() - began < 10 * 60'000 && !needs_town()) {
            if (!attackers().empty()) {
                defend();
                continue;
            }
            Creature* target = pick_prey(wanted, 45.0f);
            if (target && target->level <= level() + 1 && target->level >= level() - 4) {
                engage(*target);
            } else if (gap(me().position, *camp) > 45.0f) {
                rest();
                travel(*camp, 12.0f);
            } else {
                break;
            }
        }
        const auto now = world().now_ms();
        row().grind_minutes += static_cast<double>(now - began) / 60'000.0;
        const double stalled = static_cast<double>(now - idle_since_ms_) / 60'000.0;
        if (stalled > report_.longest_stall_minutes) {
            report_.longest_stall_minutes = stalled;
            report_.stall_level = static_cast<std::uint8_t>(level());
        }
        if (now - began < 1000) pass(30);
    }

    void note(const std::string& what) {
        if (std::find(report_.notes.begin(), report_.notes.end(), what) == report_.notes.end()) report_.notes.push_back(what);
    }

    void close_report() {
        report_.level = me().level;
        report_.hours = hours();
        for (const auto id : story_) {
            const auto* quest = quests().catalog().find(id);
            if (rewarded(id)) ++report_.story_done;
            else if (!other_branch(*quest)) report_.story_missing.push_back(id);
            else --report_.story_total;
        }
        for (const auto& [id, reason] : reasons_) {
            if (!rewarded(id)) report_.problems.push_back({id, story_.contains(id), reason});
        }
        if (level() >= 60) {
            for (const auto id : report_.story_missing) {
                if (!reasons_.contains(id)) report_.problems.push_back({id, true, "sin hacer: " + std::string(quests().has_quest(me(), id) ? "aceptada" : "no se ofrece")});
            }
        }
        std::vector<std::pair<int, std::uint32_t>> worst;
        for (const auto& [entry, times] : killers_) worst.emplace_back(times, entry);
        std::sort(worst.rbegin(), worst.rend());
        std::string text;
        for (std::size_t i = 0; i < worst.size() && i < 8; ++i) text += (i ? ", " : "") + name_of(worst[i].second) + " x" + std::to_string(worst[i].first);
        if (!text.empty()) report_.notes.push_back("le matan: " + text);
    }

    struct Offer {
        std::uint32_t item = 0, price = 0;
        std::int32_t stock = 0;
        std::uint32_t batch = 1;
    };

    Options options_;
    Report report_;
    test::TestWorld tw_;
    test::FakeClient client_;
    ObjectGuid guid_;

    std::uint64_t next_ping_ms_ = 0;
    std::uint32_t move_sequence_ = 0, cast_id_ = 0, request_ = 0, loot_id_ = 0;
    std::optional<SpellFailReason> last_failure_;
    std::optional<QuestResult> quest_result_;
    std::vector<Offer> offers_;

    Position away_;
    std::vector<Position> posts_, known_posts_;
    std::vector<std::uint32_t> vendors_, smiths_, trainers_;
    std::unordered_map<std::uint32_t, std::vector<Position>> positions_;
    std::unordered_map<std::uint32_t, std::vector<std::uint32_t>> droppers_;

    std::vector<Known> known_;
    std::unordered_map<std::uint32_t, std::uint64_t> not_before_;  // spells that have just failed
    float pull_range_ = 0.0f;
    std::size_t enemies_now_ = 0;
    std::unordered_map<std::uint64_t, std::uint64_t> avoid_;
    std::set<std::uint64_t> looted_;
    std::set<std::pair<std::uint32_t, int>> refused_;

    std::set<std::uint32_t> story_;
    std::map<std::uint32_t, int> given_up_, deaths_for_;
    std::map<std::uint32_t, std::pair<int, std::uint64_t>> later_;
    std::map<std::uint32_t, std::string> reasons_;
    std::unordered_map<std::uint32_t, int> kills_of_;
    std::map<std::uint32_t, int> killers_;
    std::uint64_t next_town_ms_ = 0, idle_since_ms_ = 0;
    int last_lesson_level_ = 1, empty_grinds_ = 0;
    bool level_changed_ = false;
};

}  // namespace

double Report::quest_xp_pct() const {
    double quest = 0, total = 0;
    for (const auto& row : levels) {
        quest += row.quest_xp;
        total += row.total_xp;
    }
    return total > 0 ? 100.0 * quest / total : 0.0;
}

Report play(const Options& options) {
    Hero hero(options);
    return hero.run();
}

void print(std::ostream& out, const Options& options, const Report& report) {
    out << std::fixed << std::setprecision(1);
    out << "== raza " << static_cast<int>(options.race) << ", clase " << static_cast<int>(options.class_id) << ", rama " << options.branch
        << ", semilla " << options.seed << "\n";
    out << "nivel  horas  %misiones  muertes  misiones  bajas  min.matando  min.viajando\n";
    for (std::size_t i = 0; i < report.levels.size(); ++i) {
        const auto& row = report.levels[i];
        const double end = i + 1 < report.levels.size() ? report.levels[i + 1].hours : report.hours;
        out << std::setw(5) << static_cast<int>(row.level) << std::setw(7) << (end - row.hours) << std::setw(11)
            << (row.total_xp > 0 ? 100.0 * row.quest_xp / row.total_xp : 0.0) << std::setw(9) << row.deaths << std::setw(10) << row.quests
            << std::setw(7) << row.kills << std::setw(13) << row.grind_minutes << std::setw(14) << row.travel_minutes << "\n";
    }
    out << "RESUMEN raza " << static_cast<int>(options.race) << " clase " << static_cast<int>(options.class_id) << " rama " << options.branch
        << ": nivel " << static_cast<int>(report.level) << " en " << report.hours << " h, " << report.quests << " misiones ("
        << report.quest_xp_pct() << " % de la experiencia), " << report.deaths << " muertes (una cada "
        << (report.deaths ? report.hours * 60.0 / report.deaths : 0.0) << " min), atasco mayor " << report.longest_stall_minutes << " min (nivel "
        << static_cast<int>(report.stall_level) << "), historia " << report.story_done << "/" << report.story_total << "\n";
    for (const auto& problem : report.problems) {
        out << "  " << (problem.story ? "HISTORIA " : "misión ") << problem.quest_id << ": " << problem.reason << "\n";
    }
    for (const auto& note : report.notes) out << "  nota: " << note << "\n";
    out.flush();
}

}  // namespace tf::playthrough
