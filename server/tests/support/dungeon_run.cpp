#include "tests/support/dungeon_run.hpp"

#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s06_spells.hpp"
#include "game/core/contracts/s07_death.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s09_items.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/core/contracts/s15_social.hpp"
#include "game/core/contracts/s21_visibility.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/core/contracts/s25_dungeons.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s08_creatures/ground_zones.hpp"
#include "game/systems/s25_dungeons/dungeon_data.hpp"
#include "tests/support/test_world.hpp"

#include <nlohmann/json.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <limits>
#include <memory>
#include <optional>
#include <random>
#include <stdexcept>
#include <tuple>

namespace tf::test {

namespace {

using std::chrono::milliseconds;
using nlohmann::json;

constexpr float kCell = 0.5f;            // the players plan on a grid of half tiles
constexpr int kSliceTicks = 5;           // and in slices of a quarter of a second
constexpr float kSlice = 0.25f;
constexpr float kSpeed = 4.0f;           // tiles per second, walking
constexpr float kMargin = 0.3f;          // they keep off the edge of an area
constexpr float kFar = 1e9f;
constexpr std::uint32_t kGcdMs = 1500;

// ---------------------------------------------------------------- skills ---

enum class Use {
    attack,       // whenever it can
    on_the_move,  // only while walking: it costs more than what one casts standing
    keep_on,      // on the target, again every `value` seconds
    buff,         // on oneself, while the aura is not there
    cooldown,     // in combat, whenever it can
    hurt,         // on oneself, below `value` % of health
    heal,         // on whoever has the least health, below `value` %
    low_power,    // below `value` % of mana or rage
    finisher,     // with `value` points or more
};

struct Skill {
    std::uint32_t spell = 0;
    Use use = Use::attack;
    float value = 0.0f;
    int until_level = 99;  // a better one replaces it from here on
};

// By order of preference. Nothing clever: what a new player would do.
const std::vector<Skill>& skills_of(std::uint8_t class_id) {
    static const std::map<std::uint8_t, std::vector<Skill>> table = {
        {1, {{1103, Use::hurt, 50}, {1120, Use::hurt, 70}, {1002, Use::buff}, {1109, Use::buff}, {1105, Use::low_power, 30},
             {1107, Use::cooldown}, {1110, Use::cooldown}, {1101, Use::keep_on, 19}, {1104, Use::keep_on, 15}, {1108, Use::attack},
             {1100, Use::attack}, {1008, Use::attack, 0, 21}, {1001, Use::attack, 0, 19}}},
        {4, {{4103, Use::hurt, 50}, {4108, Use::hurt, 45}, {4120, Use::hurt, 65}, {4110, Use::cooldown}, {4106, Use::cooldown},
             {4102, Use::keep_on, 25}, {4104, Use::keep_on, 15}, {4101, Use::finisher, 4}, {4003, Use::finisher, 4, 23},
             {4109, Use::attack}, {4100, Use::attack}, {4001, Use::attack, 0, 21}}},
        {5, {{5104, Use::heal, 80}, {5003, Use::heal, 60, 35}, {5108, Use::heal, 25}, {5105, Use::heal, 75}, {5004, Use::heal, 75, 39},
             {5101, Use::heal, 50}, {5001, Use::heal, 50, 23}, {5110, Use::low_power, 40}, {5102, Use::keep_on, 18}, {5005, Use::keep_on, 18, 27},
             {5106, Use::attack}, {5109, Use::attack}, {5100, Use::attack}, {5002, Use::attack, 0, 21}}},
        {7, {{7104, Use::hurt, 75}, {7003, Use::hurt, 60, 35}, {7108, Use::low_power, 40}, {7120, Use::low_power, 50}, {7110, Use::cooldown},
             {7105, Use::keep_on, 12}, {7109, Use::attack}, {7101, Use::on_the_move}, {7100, Use::attack}, {7001, Use::attack, 0, 21}}},
    };
    static const std::vector<Skill> none;
    const auto it = table.find(class_id);
    return it == table.end() ? none : it->second;
}

struct SpellFacts {
    std::uint8_t class_id = 0, level = 0;
    float range = 0.0f;
    std::uint32_t cast_ms = 0;
    bool on_self = true, on_enemy = false, costs_health = false;
};

bool fights_from_afar(std::uint8_t class_id) { return class_id == 5 || class_id == 7 || class_id == 8; }

// ---------------------------------------------------------------- ground ---

struct Point {
    float x = 0.0f, y = 0.0f;
};

// Where a character fits on the floor of the copy, every half tile.
struct Ground {
    int width = 0, height = 0;
    std::vector<char> free;

    static int at(float v) { return static_cast<int>(std::lround(v / kCell)); }
    bool fits(int cx, int cy) const { return cx >= 0 && cy >= 0 && cx < width && cy < height && free[index(cx, cy)] != 0; }
    std::size_t index(int cx, int cy) const { return static_cast<std::size_t>(cy) * static_cast<std::size_t>(width) + static_cast<std::size_t>(cx); }

    void read(const ITerrain& terrain, std::uint32_t map_id, int tiles_x, int tiles_y) {
        std::vector<char> tile(static_cast<std::size_t>(tiles_x) * static_cast<std::size_t>(tiles_y));
        for (int y = 0; y < tiles_y; ++y) {
            for (int x = 0; x < tiles_x; ++x) {
                tile[static_cast<std::size_t>(y * tiles_x + x)] =
                    terrain.is_walkable(map_id, static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f) ? 1 : 0;
            }
        }
        const auto walkable = [&](float x, float y) {
            const int tx = static_cast<int>(std::floor(x)), ty = static_cast<int>(std::floor(y));
            return tx >= 0 && ty >= 0 && tx < tiles_x && ty < tiles_y && tile[static_cast<std::size_t>(ty * tiles_x + tx)] != 0;
        };
        width = tiles_x * 2 + 1;
        height = tiles_y * 2 + 1;
        free.assign(static_cast<std::size_t>(width) * static_cast<std::size_t>(height), 0);
        for (int cy = 0; cy < height; ++cy) {
            for (int cx = 0; cx < width; ++cx) {
                const float x = static_cast<float>(cx) * kCell, y = static_cast<float>(cy) * kCell;
                free[index(cx, cy)] = walkable(x - 0.3f, y - 0.15f) && walkable(x + 0.3f, y - 0.15f) &&
                                      walkable(x - 0.3f, y + 0.15f) && walkable(x + 0.3f, y + 0.15f);
            }
        }
    }
    std::pair<int, int> nearest(float x, float y) const {
        const int cx = at(x), cy = at(y);
        std::pair<int, int> best{cx, cy};
        float best_distance = kFar;
        for (int r = 0; r <= 8 && best_distance == kFar; ++r) {
            for (int dy = -r; dy <= r; ++dy) {
                for (int dx = -r; dx <= r; ++dx) {
                    if (!fits(cx + dx, cy + dy)) continue;
                    const float d = std::hypot(static_cast<float>(cx + dx) * kCell - x, static_cast<float>(cy + dy) * kCell - y);
                    if (d < best_distance) {
                        best_distance = d;
                        best = {cx + dx, cy + dy};
                    }
                }
            }
        }
        return best;
    }
    // Steps to walk from every cell to (x, y), in tiles.
    std::vector<float> field_to(float x, float y) const {
        std::vector<int> cost(free.size(), std::numeric_limits<int>::max());
        auto [sx, sy] = nearest(x, y);
        // A creature can stand where a character does not fit: as close as one can get.
        const auto [px, py] = std::pair{sx, sy};
        for (int away = 1; away <= 6 && !fits(sx, sy); ++away) {
            for (int dy = -away; dy <= away; ++dy) {
                for (int dx = -away; dx <= away; ++dx) {
                    if (!fits(sx, sy) && fits(px + dx, py + dy)) std::tie(sx, sy) = std::pair{px + dx, py + dy};
                }
            }
        }
        std::array<std::vector<std::pair<int, int>>, 4> rings;  // costs 2 (straight) and 3 (diagonal)
        if (fits(sx, sy)) {
            cost[index(sx, sy)] = 0;
            rings[0].push_back({sx, sy});
        }
        for (int now = 0, empty = 0; empty < 4; ++now) {
            auto ring = std::move(rings[static_cast<std::size_t>(now % 4)]);
            rings[static_cast<std::size_t>(now % 4)].clear();
            empty = ring.empty() ? empty + 1 : 0;
            for (const auto& [cx, cy] : ring) {
                if (cost[index(cx, cy)] != now) continue;
                for (int dy = -1; dy <= 1; ++dy) {
                    for (int dx = -1; dx <= 1; ++dx) {
                        if ((dx == 0 && dy == 0) || !fits(cx + dx, cy + dy)) continue;
                        if (dx != 0 && dy != 0 && (!fits(cx + dx, cy) || !fits(cx, cy + dy))) continue;
                        const int next = now + (dx != 0 && dy != 0 ? 3 : 2);
                        auto& there = cost[index(cx + dx, cy + dy)];
                        if (next >= there) continue;
                        there = next;
                        rings[static_cast<std::size_t>(next % 4)].push_back({cx + dx, cy + dy});
                    }
                }
            }
        }
        std::vector<float> out(cost.size());
        for (std::size_t i = 0; i < cost.size(); ++i) {
            out[i] = cost[i] == std::numeric_limits<int>::max() ? kFar : static_cast<float>(cost[i]) * kCell / 2.0f;
        }
        return out;
    }
};

// A warned area as it arrived in SMSG_GROUND_ZONE. Several messages of the same
// moment that mark safe places are one: it is enough to be in any of them.
struct Warning {
    std::uint64_t caster = 0;
    std::vector<std::uint32_t> ids;
    std::vector<s08::GroundArea> areas;
    bool safe = false;
    std::uint8_t style = 0;
    std::uint64_t seen_at = 0, hits_at = 0, ends_at = 0;
    std::vector<char> danger;  // by cell of the ground, with a margin

    bool inside(float x, float y) const {
        return std::any_of(areas.begin(), areas.end(), [&](const s08::GroundArea& a) { return a.contains(x, y); });
    }
    bool hits(float x, float y) const { return inside(x, y) != safe; }
};

// --------------------------------------------------------------- players ---

struct Bot {
    FakeClient client;
    ObjectGuid guid;
    std::uint8_t class_id = 0;
    bool healer = false;

    std::uint32_t sequence = 0, request = 0;
    std::map<std::uint32_t, std::uint64_t> knows_at;  // area id -> when it reacts
    std::uint64_t casting_until = 0, gcd_until = 0;
    std::map<std::uint32_t, std::uint64_t> ready_at;                           // spell
    std::map<std::pair<std::uint64_t, std::uint32_t>, std::uint64_t> kept_on;  // (unit, spell) -> until
    ObjectGuid attacking;
    std::uint64_t next_attack_ms = 0, next_repop_ms = 0;

    Point waypoint;
    bool walking = false;
    std::uint64_t replan_at = 0;
    Point last;                  // where it was after the last tick
    Point stepped;               // what its own input should have moved it
    std::array<Point, 6> carried{};  // what the ground did, tick by tick
    std::size_t carried_next = 0;
    float pull = 0.0f;  // the current it feels towards the boss, tiles per second
    std::uint64_t pull_until = 0;
    bool was_dead = false;
};

constexpr std::array<Point, 9> kWays = {{{0, 0}, {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}}};

struct Runner {
    DungeonRunSetup setup;
    std::string root;  // server/data
    std::unique_ptr<TestWorld> tw;
    s25::Dungeon dungeon;
    std::map<std::uint32_t, SpellFacts> spells;
    std::vector<std::unique_ptr<Bot>> bots;
    std::uint32_t map_id = 0;
    Ground ground;
    std::uint64_t ground_until = 0;
    std::map<std::pair<int, int>, std::vector<float>> fields;  // by the cell they lead to
    std::vector<Warning> warnings;
    std::mt19937_64 rng;
    DungeonRunResult out;

    // The fight with a boss that is going on.
    BossRun* fight = nullptr;
    ObjectGuid boss;
    int phase = 1;
    std::uint64_t fight_started = 0;
    std::map<std::uint64_t, std::string> last_blow;  // by player

    explicit Runner(const DungeonRunSetup& s) : setup(s), root(s.data_dir.empty() ? TF_DATA_DIR : s.data_dir), rng(s.seed * 7919) {
        std::string error;
        dungeon = s25::parse_dungeon(setup.dungeon, read(root + "/s25_dungeons/" + setup.dungeon + ".json"), error).value();
        for (const auto& file : std::filesystem::directory_iterator(root + "/s06_spells/spells")) {
            const auto book = read(file.path().generic_string());
            for (const auto& row : book.at("spells")) {
                SpellFacts facts;
                facts.class_id = row.value("class_id", std::uint8_t{0});
                facts.level = row.value("spell_level", std::uint8_t{1});
                facts.range = row.value("range", 0.0f);
                facts.cast_ms = row.value("cast_time_ms", 0u);
                facts.costs_health = row.value("health_cost_pct", 0) > 0;
                const auto target = row.value("target_type", std::string("SELF"));
                facts.on_self = target == "SELF";
                facts.on_enemy = target == "ENEMY";
                spells[row.at("spell_id").get<std::uint32_t>()] = facts;
            }
        }
        const auto seed = std::to_string(setup.seed);
        tw = std::make_unique<TestWorld>(std::vector<std::string>{"*"},
                                         "World.DataDir = " + root + "\nCombat.RandomSeed = " + seed + "\nSpells.RandomSeed = " + seed +
                                             "\nCreatures.Seed = " + seed + "\nCharacters.EnumIntervalMs = 0\n");
        if (!tw->installed_ok()) throw std::runtime_error("dungeon_run: the server did not start with this data");
        world().events().subscribe<DamageDealt>([this](const DamageDealt& e) { on_damage(e); });
        tw->tick();
    }

    static json read(const std::string& path) {
        std::ifstream file(path);
        if (!file) throw std::runtime_error("dungeon_run: cannot read " + path);
        return json::parse(file);
    }

    World& world() { return tw->world(); }
    std::uint64_t now() { return world().now_ms(); }
    template <class T>
    T& service() { return *world().services().get<T>(); }
    Player& player(const Bot& bot) { return *world().find_player(bot.guid); }
    bool alive(const Bot& bot) { return service<IDeath>().death_state(player(bot)) == IDeath::State::alive; }
    double health(const Entity& unit) {
        return static_cast<double>(service<IUnitStats>().health(unit)) / std::max(1u, service<IUnitStats>().max_health(unit));
    }
    bool anybody_alive() {
        return std::any_of(bots.begin(), bots.end(), [&](const auto& bot) { return alive(*bot); });
    }

    // ----------------------------------------------------------- set up ---

    void wear_best(Bot& bot) {
        Player& p = player(bot);
        auto& items = service<IItems>();
        const bool caster = fights_from_afar(bot.class_id);
        std::map<int, std::pair<double, std::uint32_t>> best;  // by inventory type
        for (std::uint32_t id = 100; id < 6000; ++id) {
            const auto* item = items.info(id);
            if (!item || (item->item_class != 2 && item->item_class != 3) || static_cast<int>(item->quality) > 2 || !items.can_use(p, id)) continue;
            double score = 0.02 * item->armor;
            for (const auto& line : item->stats) {
                switch (static_cast<ItemStat>(line.type)) {
                    case ItemStat::attack: score += 2.0 * line.value; break;
                    case ItemStat::health: score += 0.8 * line.value; break;
                    case ItemStat::crit: score += 0.7 * line.value; break;
                    case ItemStat::energy: score += (caster ? 0.8 : 0.0) * line.value; break;
                    case ItemStat::energy_regen: score += (caster ? 1.0 : 0.0) * line.value; break;
                    case ItemStat::defense: score += (caster ? 0.0 : 0.3) * line.value; break;
                    default: break;
                }
            }
            if (item->item_class == 2 && item->weapon_speed_ms > 0) {
                score += (caster ? 0.5 : 6.0) * (item->damage_min + item->damage_max) * 500.0 / item->weapon_speed_ms;
            }
            int slot = item->inventory_type;
            if (slot == 13 || slot == 14 || slot == 15) slot = 13;  // the main hand takes one of them
            if (slot >= 16 && slot != 17) continue;                 // no shields, bows nor bags
            auto& mine = best[slot];
            if (score > mine.first) mine = {score, id};
        }
        for (const auto& [slot, choice] : best) {
            if (!service<IInventory>().add_item(p, choice.second, 1).ok) continue;
            std::uint64_t guid = 0;
            for (const auto* instance : items.instances(p)) {
                if (instance->entry == choice.second) guid = instance->guid;
            }
            for (std::uint8_t place = 21; place < 37; ++place) {
                bot.client.send(Opcode::CMSG_EQUIP_ITEM, [&](ByteBuffer& b) {
                    b.write_u32(++bot.request);
                    b.write_u8(0);
                    b.write_u8(place);
                    b.write_u64(guid);
                });
                tw->tick();
                if (equipped(p, choice.second)) break;
            }
        }
    }
    bool equipped(const Player& p, std::uint32_t item) {
        for (std::uint8_t slot = 0; slot < 17; ++slot) {
            if (service<IInventory>().equipped_item(p, slot) == item) return true;
        }
        return false;
    }

    void enter() {
        const int level = setup.level != 0 ? setup.level : (dungeon.min_level + dungeon.max_level) / 2;
        const auto place = service<ITerrain>().place(dungeon.entrances[static_cast<std::size_t>(Faction::seal)]);
        if (!place) throw std::runtime_error("dungeon_run: the entrance of " + setup.dungeon + " is not on the map");
        const bool has_healer = setup.classes.size() > 1;
        for (std::size_t i = 0; i < setup.classes.size(); ++i) {
            bots.push_back(std::make_unique<Bot>(Bot{tw->connect(), {}, setup.classes[i]}));
            Bot& bot = *bots.back();
            bot.healer = has_healer && bot.class_id == 5;
            PlayerSpec spec;
            spec.name = std::string("Heroe") + static_cast<char>('a' + i);
            spec.class_id = bot.class_id;
            spec.level = static_cast<std::uint8_t>(level);
            spec.account_id = static_cast<std::uint32_t>(100 + i);
            spec.position = {place->map_id, place->x, place->y, Facing::south};
            bot.guid = tw->spawn_player(bot.client, spec).guid();
            world().events().publish(PlayerEnteredWorld{bot.guid, false});
            tw->advance(milliseconds(300));
            for (const auto& [id, facts] : spells) {
                if (facts.class_id == bot.class_id && facts.level <= level && id % 1000 < 500) service<ISpells>().learn_spell(player(bot), id);
            }
            wear_best(bot);
            auto& stats = service<IUnitStats>();
            stats.recalculate(player(bot));
            stats.set_health(player(bot), stats.max_health(player(bot)));
            stats.modify_power(player(bot), 1'000'000);
            if (setup.verbose) {
                std::cout << "class " << int(bot.class_id) << " level " << level << ": " << stats.max_health(player(bot)) << " health, "
                          << stats.armor(player(bot)) << " armor, " << stats.derived(player(bot)).attack_power << " attack power, "
                          << stats.derived(player(bot)).spell_power << " spell power\n";
            }
        }
        for (std::size_t i = 1; i < bots.size(); ++i) {
            bots[0]->client.send(Opcode::CMSG_GROUP_INVITE, [&](ByteBuffer& b) { b.write_string(player(*bots[i]).name); });
            tw->tick();
            bots[i]->client.send(Opcode::CMSG_GROUP_ACCEPT);
            tw->advance(milliseconds(1100));
        }
        for (auto& bot : bots) {
            bot->client.send(Opcode::CMSG_DUNGEON_ENTER, [&](ByteBuffer& b) { b.write_u32(dungeon.id); });
            tw->tick();
        }
        map_id = player(*bots[0]).position.map_id;
        out.entered = std::all_of(bots.begin(), bots.end(), [&](const auto& bot) {
            return is_instance_map(map_id) && player(*bot).position.map_id == map_id;
        });
        for (auto& bot : bots) bot->last = {player(*bot).position.x, player(*bot).position.y};
    }

    // ------------------------------------------------------ what they see ---

    void listen(Bot& bot) {
        std::normal_distribution<float> late(setup.reaction_s, setup.reaction_s * 0.25f);
        for (auto& packet : bot.client.take_received()) {
            auto& b = packet.payload;
            switch (packet.opcode) {
                case Opcode::SMSG_GROUND_ZONE: {
                    const auto id = b.read_u32().value();
                    see(id, b);
                    bot.knows_at[id] = now() + static_cast<std::uint64_t>(1000.0f * std::max(0.15f, late(rng)));
                    break;
                }
                case Opcode::SMSG_GROUND_ZONE_REMOVED: {
                    const auto id = b.read_u32().value();
                    std::erase_if(warnings, [&](const Warning& w) { return std::find(w.ids.begin(), w.ids.end(), id) != w.ids.end(); });
                    break;
                }
                case Opcode::SMSG_ENCOUNTER: {
                    if (b.read_u64().value() != boss.raw) break;
                    b.read_u32();
                    b.read_u8();
                    phase = b.read_u8().value();
                    break;
                }
                case Opcode::SMSG_SPELL_START: {
                    if (b.read_u64().value() != bot.guid.raw) break;
                    b.read_u32();
                    b.read_u32();
                    b.read_u64();
                    bot.casting_until = now() + b.read_u32().value();
                    bot.gcd_until = now() + kGcdMs;
                    break;
                }
                case Opcode::SMSG_SPELL_GO:
                    if (b.read_u64().value() == bot.guid.raw) bot.casting_until = 0;
                    break;
                case Opcode::SMSG_SPELL_FAILED: {
                    if (b.read_u64().value() != bot.guid.raw) break;
                    b.read_u32();
                    const auto spell = b.read_u32().value();
                    if (setup.verbose) std::cout << "  class " << int(bot.class_id) << ": spell " << spell << " fails, reason " << int(b.read_u8().value()) << "\n";
                    if (bot.casting_until > now()) bot.gcd_until = 0;
                    bot.casting_until = 0;
                    bot.ready_at[spell] = now() + 600;
                    std::erase_if(bot.kept_on, [&](const auto& k) { return k.first.second == spell; });
                    break;
                }
                case Opcode::SMSG_COOLDOWN: {
                    const auto spell = b.read_u32().value();
                    const auto cooldown = b.read_u32().value();
                    b.read_u32();
                    bot.ready_at[spell] = now() + cooldown;
                    bot.gcd_until = std::max(bot.gcd_until, now() + b.read_u32().value());
                    break;
                }
                default: break;
            }
        }
    }

    void see(std::uint32_t id, ByteBuffer& b) {
        for (const auto& w : warnings) {
            if (std::find(w.ids.begin(), w.ids.end(), id) != w.ids.end()) return;  // another player saw it before
        }
        Warning warning;
        warning.caster = b.read_u64().value();
        b.read_u32();
        s08::GroundArea area;
        area.shape = static_cast<GroundShape>(b.read_u8().value());
        warning.style = b.read_u8().value();
        warning.safe = static_cast<GroundStyle>(warning.style) == GroundStyle::GROUND_SAFE;
        area.x = b.read_f32().value();
        area.y = b.read_f32().value();
        area.size_a = b.read_f32().value();
        area.size_b = b.read_f32().value();
        area.angle = b.read_f32().value();
        warning.seen_at = now();
        warning.hits_at = now() + b.read_u32().value();
        warning.ends_at = warning.hits_at + b.read_u32().value();
        const int tiles = b.read_u8().value();
        for (int i = 0; i < tiles; ++i) {
            const auto x = b.read_i32().value();
            area.tiles.emplace_back(x, b.read_i32().value());
        }
        std::sort(area.tiles.begin(), area.tiles.end());
        Warning* mine = nullptr;
        for (auto& w : warnings) {
            if (warning.safe && w.safe && w.caster == warning.caster && w.seen_at == warning.seen_at && w.hits_at == warning.hits_at) mine = &w;
        }
        if (!mine) {
            warnings.push_back(std::move(warning));
            mine = &warnings.back();
            if (fight) ++fight->areas;
        }
        mine->ids.push_back(id);
        mine->areas.push_back(std::move(area));
        mine->danger.clear();
    }

    void draw(Warning& w) {
        w.danger.assign(ground.free.size(), 0);
        for (int cy = 0; cy < ground.height; ++cy) {
            for (int cx = 0; cx < ground.width; ++cx) {
                const auto i = ground.index(cx, cy);
                if (!ground.free[i]) continue;
                const float x = static_cast<float>(cx) * kCell, y = static_cast<float>(cy) * kCell;
                w.danger[i] = w.hits(x, y) || w.hits(x - kMargin, y) || w.hits(x + kMargin, y) || w.hits(x, y - kMargin) || w.hits(x, y + kMargin);
            }
        }
    }

    void on_damage(const DamageDealt& e) {
        if (fight && std::any_of(bots.begin(), bots.end(), [&](const auto& b) { return b->guid == e.attacker; })) {
            const Creature* it = world().find_creature(boss);
            auto& dealt = fight->dealt[e.spell_id];
            ++dealt.hits;
            if (it) dealt.health += static_cast<double>(e.amount) / std::max(1u, service<IUnitStats>().max_health(*it));
        }
        const Bot* bot = nullptr;
        for (const auto& b : bots) {
            if (b->guid == e.victim) bot = b.get();
        }
        const Creature* from = world().find_creature(e.attacker);
        if (!bot || !from) return;
        const Player& victim = player(*bot);
        const double part = static_cast<double>(e.amount) / std::max(1u, service<IUnitStats>().max_health(victim));
        const Warning* area = nullptr;
        for (const auto& w : warnings) {
            if (w.caster != e.attacker.raw || now() + 60 < w.hits_at || now() > w.ends_at + 60) continue;
            if (w.hits(victim.position.x, victim.position.y)) area = &w;
        }
        // A blow of its hand at that same moment is much smaller than an area.
        if (area && e.spell_id == 0 && e.amount <= service<ICreatures>().attack_info(*from).max_damage && part < 0.1) area = nullptr;
        std::string what = service<ICreatures>().info(from->entry)->name + ": ";
        if (area) {
            static const char* const shapes[] = {"circle", "ring", "line", "cone", "tiles"};
            what += std::string(area->safe ? "outside a safe " : "") + shapes[static_cast<int>(area->areas.front().shape)] + " in phase " + std::to_string(phase);
        } else {
            what += e.spell_id != 0 ? "spell " + std::to_string(e.spell_id) : "blows";
        }
        last_blow[e.victim.raw] = what;
        if (!fight || fight_started == 0) return;
        auto& mine = fight->damage[what];
        ++mine.hits;
        mine.health += part;
        if (area) ++fight->areas_eaten;
        if (setup.verbose && (area || part > 0.15)) {
            std::cout << "  " << static_cast<double>(now() - fight_started) / 1000.0 << " s: class " << int(bot->class_id) << " -"
                      << static_cast<int>(part * 100) << " % (" << static_cast<int>(health(victim) * 100) << " % left) " << what << " at "
                      << victim.position.x << ", " << victim.position.y << "\n";
        }
    }

    // ---------------------------------------------------------- walking ---

    const std::vector<float>& field(float x, float y) {
        const auto cell = ground.nearest(x, y);
        auto it = fields.find(cell);
        if (it == fields.end()) {
            if (fields.size() > 40) fields.clear();
            it = fields.emplace(cell, ground.field_to(x, y)).first;
        }
        return it->second;
    }

    Point drift(const Bot& bot) const {
        Point sum;
        for (const auto& c : bot.carried) {
            sum.x += c.x / static_cast<float>(bot.carried.size());
            sum.y += c.y / static_cast<float>(bot.carried.size());
        }
        return {sum.x / 0.05f, sum.y / 0.05f};  // tiles per second
    }

    // A current that goes to the boss, or away from it: it turns with whoever moves
    // around it and dies at its feet. Above 0, towards it.
    struct Pull {
        int x = 0, y = 0;
        float speed = 0.0f;
        std::pair<int, int> carry(int cx, int cy, int slice) const {
            const auto dx = static_cast<float>(x - cx), dy = static_cast<float>(y - cy);
            const float length = std::hypot(dx, dy);
            if (length < 1.0f) return {0, 0};
            const auto along = static_cast<float>(Ground::at(speed * kSlice * static_cast<float>(slice)) - Ground::at(speed * kSlice * static_cast<float>(slice - 1)));
            const float step = std::min(along, length);
            return {static_cast<int>(std::lround(dx / length * step)), static_cast<int>(std::lround(dy / length * step))};
        }
    };
    std::optional<Pull> pull_of(Bot& bot, const Point& push) {
        const Creature* it = world().find_creature(boss);
        const float speed = std::hypot(push.x, push.y);
        if (!it) return std::nullopt;
        const Player& p = player(bot);
        const float dx = it->position.x - p.position.x, dy = it->position.y - p.position.y, length = std::hypot(dx, dy);
        if (speed > 0.5f && length > 1.0f) {
            const float along = (dx * push.x + dy * push.y) / length;
            if (std::abs(along) > 0.95f * speed) {
                bot.pull = along;
                bot.pull_until = now() + 600;
            } else {
                bot.pull_until = 0;
            }
        }
        if (now() > bot.pull_until) return std::nullopt;
        const auto [cx, cy] = ground.nearest(it->position.x, it->position.y);
        return Pull{cx, cy, bot.pull};
    }

    // Where to go now to end within `stop` tiles of the goal without being caught
    // by any area it knows of, or by as few as possible: every way of walking for
    // the next slices, a quarter of a second each.
    void plan(Bot& bot, const std::vector<float>& goal, float stop) {
        const Player& p = player(bot);
        const auto time = now();
        std::vector<const Warning*> known;
        std::uint64_t last_hit = time;
        for (auto& w : warnings) {
            const bool knows = std::any_of(w.ids.begin(), w.ids.end(), [&](std::uint32_t id) {
                const auto it = bot.knows_at.find(id);
                return it != bot.knows_at.end() && it->second <= time;
            });
            if (!knows || !setup.dodges) continue;
            if (w.danger.size() != ground.free.size()) draw(w);
            known.push_back(&w);
            last_hit = std::max(last_hit, w.hits_at);
        }
        const int slices = std::clamp(static_cast<int>(static_cast<float>(last_hit - time) / 1000.0f / kSlice) + 3, 4, 28);
        const Point push = drift(bot);
        const auto pull = pull_of(bot, push);
        const int reach = 2 * slices + static_cast<int>(std::hypot(push.x, push.y) * kSlice * static_cast<float>(slices) / kCell) + 2;
        const auto [start_x, start_y] = ground.nearest(p.position.x, p.position.y);
        const int side = 2 * reach + 1;
        const auto local = [&](int cx, int cy) {
            return static_cast<std::size_t>(cy - start_y + reach) * static_cast<std::size_t>(side) + static_cast<std::size_t>(cx - start_x + reach);
        };
        struct Node {
            float cost = kFar;
            std::uint8_t first = 0;
        };
        std::vector<Node> current(static_cast<std::size_t>(side) * static_cast<std::size_t>(side)), next;
        current[local(start_x, start_y)].cost = 0.0f;
        // Stay, half a tile or a tile straight, half a tile to each side in
        // diagonal and, one slice of every three, a whole one: that is its pace.
        static constexpr std::array<std::pair<int, int>, 17> kMoves = {
            {{0, 0}, {0, -1}, {1, -1}, {1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -2}, {2, 0}, {0, 2}, {-2, 0}, {2, -2}, {2, 2}, {-2, 2}, {-2, -2}}};
        std::vector<char> threatened(ground.free.size(), 0);
        for (const auto* w : known) {
            for (std::size_t i = 0; i < threatened.size(); ++i) threatened[i] |= w->danger[i];
        }
        for (int k = 1; k <= slices; ++k) {
            const auto at = time + static_cast<std::uint64_t>(k) * 250;
            std::vector<std::pair<const Warning*, float>> now_on;
            for (const auto* w : known) {
                const bool active = w->ends_at > w->hits_at;
                const auto until = active ? w->ends_at : w->hits_at + 200;
                if (at + 200 >= w->hits_at && at <= until) now_on.emplace_back(w, active && at > w->hits_at + 250 ? 40.0f : 100.0f);
            }
            const auto shift = [&](float v) {
                return Ground::at(v * kSlice * static_cast<float>(k)) - Ground::at(v * kSlice * static_cast<float>(k - 1));
            };
            const int drift_x = shift(push.x), drift_y = shift(push.y);
            const bool casting = bot.casting_until > at;
            next.assign(current.size(), {});
            const int carry = std::max(std::abs(drift_x) + std::abs(drift_y), pull ? Ground::at(std::abs(pull->speed) * kSlice) + 2 : 0);
            const int far = reach - 2 - carry;
            for (int cy = start_y - far; cy <= start_y + far; ++cy) {
                for (int cx = start_x - far; cx <= start_x + far; ++cx) {
                    const Node& from = current[local(cx, cy)];
                    if (from.cost >= kFar) continue;
                    const std::size_t moves = at / 250 % 3 == 0 ? kMoves.size() : kMoves.size() - 4;
                    for (std::size_t m = 0; m < moves; ++m) {
                        const auto [mx, my] = kMoves[m];
                        int tx = cx + mx, ty = cy + my;
                        if (!ground.fits(tx, ty)) continue;
                        if (mx != 0 && my != 0 && (!ground.fits(cx + mx, cy) || !ground.fits(cx, cy + my))) continue;
                        if ((std::abs(mx) == 2 || std::abs(my) == 2) && !ground.fits(cx + mx / 2, cy + my / 2)) continue;
                        int carry_x = drift_x, carry_y = drift_y;
                        if (pull) std::tie(carry_x, carry_y) = pull->carry(tx, ty, k);
                        if (carry_x != 0 && ground.fits(tx + carry_x, ty)) tx += carry_x;
                        if (carry_y != 0 && ground.fits(tx, ty + carry_y)) ty += carry_y;
                        const auto cell = ground.index(tx, ty);
                        // A little for every moment away from its place, or where something
                        // is going to fall, so that it does not leave it for later.
                        const auto length = static_cast<float>(std::max(std::abs(mx), std::abs(my)));
                        float cost = from.cost + 0.01f * std::clamp(goal[cell] - stop, 0.0f, 10.0f) + (m != 0 && casting ? 1.0f : 0.025f * length);
                        if (threatened[cell]) cost += 0.15f;
                        for (const auto& [w, pain] : now_on) {
                            if (w->danger[cell]) cost += pain;
                        }
                        Node& to = next[local(tx, ty)];
                        if (cost >= to.cost) continue;
                        to.cost = cost;
                        to.first = k == 1 ? static_cast<std::uint8_t>(m) : from.first;
                    }
                }
            }
            std::swap(current, next);
        }
        float best = kFar * 2;
        std::uint8_t first = 0;
        for (int cy = start_y - reach; cy <= start_y + reach; ++cy) {
            for (int cx = start_x - reach; cx <= start_x + reach; ++cx) {
                const Node& node = current[local(cx, cy)];
                if (node.cost >= kFar) continue;
                const float cost = node.cost + std::min(1000.0f, std::max(0.0f, goal[ground.index(cx, cy)] - stop));
                if (cost >= best) continue;
                best = cost;
                first = node.first;
            }
        }
        const auto [mx, my] = kMoves[first];
        bot.walking = first != 0 || std::hypot(static_cast<float>(start_x) * kCell - p.position.x, static_cast<float>(start_y) * kCell - p.position.y) > 0.3f;
        bot.waypoint = {static_cast<float>(start_x + mx) * kCell, static_cast<float>(start_y + my) * kCell};
    }

    bool arrived(const Bot& bot) {
        const Player& p = player(bot);
        return std::abs(bot.waypoint.x - p.position.x) <= 0.1f && std::abs(bot.waypoint.y - p.position.y) <= 0.1f;
    }

    void walk(Bot& bot) {
        const Player& p = player(bot);
        std::uint8_t way = 0;
        if (bot.walking) {
            const float dx = bot.waypoint.x - p.position.x, dy = bot.waypoint.y - p.position.y;
            const int sx = dx > 0.1f ? 1 : dx < -0.1f ? -1 : 0, sy = dy > 0.1f ? 1 : dy < -0.1f ? -1 : 0;
            for (std::uint8_t i = 0; i < kWays.size(); ++i) {
                if (static_cast<int>(kWays[i].x) == sx && static_cast<int>(kWays[i].y) == sy) way = i;
            }
        }
        bot.client.send(Opcode::CMSG_MOVE_INPUT, [&](ByteBuffer& b) {
            b.write_u32(++bot.sequence);
            b.write_u8(way);
            b.write_u8(0);
        });
        const float length = kSpeed * 0.05f * (kWays[way].x != 0 && kWays[way].y != 0 ? 0.70710678f : 1.0f);
        bot.stepped = {kWays[way].x * length, kWays[way].y * length};
        // It goes with the floor: the waypoint moves with whoever is being pushed.
        const Point push = drift(bot);
        bot.waypoint.x += push.x * 0.05f;
        bot.waypoint.y += push.y * 0.05f;
    }

    // What moved it, other than its own steps.
    void feel(Bot& bot) {
        const Player& p = player(bot);
        const auto carried_by = [](float moved, float stepped) {
            if (std::abs(moved) < 0.01f) return 0.0f;  // a wall stopped it
            const float rest = moved - stepped;
            return std::abs(rest) < 0.01f || std::abs(rest) > 0.6f ? 0.0f : rest;  // a teleport or a blow is not a current
        };
        bot.carried[bot.carried_next++ % bot.carried.size()] = {carried_by(p.position.x - bot.last.x, bot.stepped.x),
                                                                carried_by(p.position.y - bot.last.y, bot.stepped.y)};
        bot.last = {p.position.x, p.position.y};
    }

    // --------------------------------------------------------- fighting ---

    std::vector<Creature*> enemies() {
        std::vector<Creature*> list;
        auto& creatures = service<ICreatures>();
        world().for_each_creature([&](Creature& c) {
            if (c.position.map_id == map_id && service<IUnitStats>().is_alive(c) && !creatures.is_corpse(c.guid()) && creatures.in_combat(c) &&
                service<ICombat>().can_attack(player(*bots[0]), c)) {
                list.push_back(&c);
            }
        });
        return list;
    }

    // Whoever is not the boss first, from the weakest up, unless it takes no damage.
    Creature* choose_target(const Bot& bot, const std::vector<Creature*>& list) {
        const auto& away = field(player(bot).position.x, player(bot).position.y);
        Creature* best = nullptr;
        double best_score = kFar;
        for (Creature* c : list) {
            const auto [cx, cy] = ground.nearest(c->position.x, c->position.y);
            if (!ground.fits(cx, cy)) continue;
            const float distance = away[ground.index(cx, cy)];
            if (distance >= 60.0f) continue;
            double score = service<IUnitStats>().health(*c) + 5.0 * distance;
            if (c->guid() == boss) score += 1e6;
            const float taken = service<ICreatures>().damage_taken_multiplier(*c);
            if (taken < 0.3f) score += 1e7;
            if (score < best_score) {
                best_score = score;
                best = c;
            }
        }
        return best;
    }

    void act(Bot& bot, Creature* target) {
        Player& p = player(bot);
        auto& stats = service<IUnitStats>();
        const auto time = now();
        if (target && time >= bot.next_attack_ms && (bot.attacking != target->guid() || service<ICombat>().victim_of(p) != target->guid())) {
            bot.client.send(Opcode::CMSG_ATTACK_START, [&](ByteBuffer& b) {
                b.write_u64(target->guid().raw);
                b.write_u8(0);
            });
            bot.attacking = target->guid();
            bot.next_attack_ms = time + 300;
        }
        if (setup.verbose && time % 10000 < 50) {
            std::cout << "  " << static_cast<double>(time) / 1000 << " s: class " << int(bot.class_id) << " health " << stats.health(p) << "/" << stats.max_health(p)
                      << " power " << stats.power(p) << "/" << stats.max_power(p) << (bot.walking ? " walking" : "") << " at " << p.position.x << ", " << p.position.y;
            if (target) {
                std::cout << " against " << target->entry << " (" << static_cast<int>(health(*target) * 100) << " %, takes " << service<ICreatures>().damage_taken_multiplier(*target)
                          << ") at " << target->position.x << ", " << target->position.y;
            }
            std::cout << "\n";
        }
        if (bot.casting_until > time || bot.gcd_until > time) return;
        const bool fighting = service<ICombat>().in_combat(p);
        const double power = stats.max_power(p) == 0 ? 1.0 : static_cast<double>(stats.power(p)) / stats.max_power(p);
        for (const auto& skill : skills_of(bot.class_id)) {
            const auto facts = spells.find(skill.spell);
            if (facts == spells.end() || facts->second.level > p.level || p.level >= skill.until_level) continue;
            if (const auto ready = bot.ready_at.find(skill.spell); ready != bot.ready_at.end() && ready->second > time) continue;
            const SpellFacts& spell = facts->second;
            if (spell.cast_ms > 0 && bot.walking) continue;
            Entity* on = spell.on_enemy ? static_cast<Entity*>(target) : &p;
            if (!on) continue;
            if (bot.healer && spell.on_enemy && power < 0.5) continue;  // it keeps its mana for the others
            const auto kept = std::pair{on->guid().raw, skill.spell};
            switch (skill.use) {
                case Use::attack: break;
                case Use::on_the_move:
                    if (!bot.walking) continue;
                    break;
                case Use::keep_on:
                    if (const auto it = bot.kept_on.find(kept); it != bot.kept_on.end() && it->second > time) continue;
                    if (stats.health(*on) < stats.max_health(p)) continue;  // not worth it
                    break;
                case Use::buff:
                    if (service<ISpells>().has_aura(p, skill.spell)) continue;
                    break;
                case Use::cooldown:
                    if (!fighting) continue;
                    break;
                case Use::hurt:
                    if (!fighting || health(p) * 100 > skill.value) continue;
                    break;
                case Use::low_power:
                    if (!fighting || power * 100 > skill.value || (spell.costs_health && health(p) < 0.6)) continue;
                    break;
                case Use::finisher:
                    if (stats.secondary_power(p) < static_cast<std::uint32_t>(skill.value)) continue;
                    break;
                case Use::heal: {
                    on = nullptr;
                    double worst = skill.value / 100.0;
                    for (auto& other : bots) {
                        if (!alive(*other) || (!bot.healer && other.get() != &bot)) continue;
                        Player& ally = player(*other);
                        const bool has = service<ISpells>().has_aura(ally, skill.spell);
                        if (has || health(ally) >= worst || (!spell.on_self && service<IVisibility>().distance(p, ally) > spell.range)) continue;
                        worst = health(ally);
                        on = &ally;
                    }
                    break;
                }
            }
            if (!on || (spell.on_enemy && service<IVisibility>().distance(p, *on) > spell.range)) continue;
            bot.client.send(Opcode::CMSG_CAST_SPELL, [&](ByteBuffer& b) {
                b.write_u32(++bot.request);
                b.write_u32(skill.spell);
                b.write_u64(spell.on_self ? 0 : on->guid().raw);
                b.write_f32(on->position.x);
                b.write_f32(on->position.y);
            });
            if (skill.use == Use::keep_on) bot.kept_on[kept] = time + static_cast<std::uint64_t>(skill.value * 1000);
            bot.ready_at[skill.spell] = std::max(bot.ready_at[skill.spell], time + 100);  // until the answer comes
            return;
        }
    }

    // ------------------------------------------------------------- tick ---

    // Everybody does their part for a tick. `goal` is where the leader goes when
    // there is nobody to fight.
    void step(std::optional<Point> goal, float stop) {
        if (now() >= ground_until) {
            const auto* floor = service<ITerrain>().static_map(map_id);
            Ground fresh;
            fresh.read(service<ITerrain>(), map_id, floor->width_chunks * 64, floor->height_chunks * 64);
            if (fresh.free != ground.free) {
                ground = std::move(fresh);
                fields.clear();
                for (auto& w : warnings) w.danger.clear();
            }
            ground_until = now() + 1000;
        }
        std::erase_if(warnings, [&](const Warning& w) { return now() > w.ends_at + 100; });
        const auto foes = enemies();
        const Bot* leader = nullptr;
        for (auto& bot : bots) {
            if (!leader && alive(*bot)) leader = bot.get();
        }
        for (auto& each : bots) {
            Bot& bot = *each;
            Player& p = player(bot);
            if (now() % 10'000 < 50) bot.client.send(Opcode::CMSG_PING, [](ByteBuffer& b) { b.write_u32(1); });
            if (!alive(bot)) {
                if (now() >= bot.next_repop_ms) {
                    bot.client.send(Opcode::CMSG_REPOP_REQUEST);
                    bot.next_repop_ms = now() + 1500;
                }
                continue;
            }
            Creature* target = foes.empty() ? nullptr : choose_target(*leader, foes);
            if (now() >= bot.replan_at || (bot.walking && arrived(bot))) {
                bot.replan_at = now() + kSliceTicks * 50;
                if (target) {
                    const float gap = p.radius + target->radius;
                    const float range = fights_from_afar(bot.class_id) ? 6.5f + gap : 0.7f + gap;
                    plan(bot, field(target->position.x, target->position.y), range);
                } else if (&bot != leader) {
                    plan(bot, field(player(*leader).position.x, player(*leader).position.y), 2.0f);
                } else if (goal) {
                    plan(bot, field(goal->x, goal->y), stop);
                } else {
                    plan(bot, field(p.position.x, p.position.y), 0.5f);
                }
            }
            act(bot, target);
            walk(bot);
        }
        tw->tick();
        for (auto& bot : bots) {
            listen(*bot);
            feel(*bot);
            const bool dead = !alive(*bot);
            if (dead && !bot->was_dead) {
                if (fight) {
                    ++fight->deaths;
                    ++fight->deaths_last;
                } else {
                    ++out.pack_deaths;
                    ++out.killed_by[last_blow[bot->guid.raw]];
                }
                if (setup.verbose) std::cout << "  class " << int(bot->class_id) << " dies: " << last_blow[bot->guid.raw] << "\n";
            }
            bot->was_dead = dead;
            if (!dead) (fight ? fight->lowest_health : out.pack_lowest_health) = std::min(fight ? fight->lowest_health : out.pack_lowest_health, health(player(*bot)));
        }
    }

    Creature* find(std::uint32_t entry) {
        Creature* found = nullptr;
        world().for_each_creature([&](Creature& c) {
            if (c.entry == entry && c.position.map_id == map_id && service<IUnitStats>().is_alive(c)) found = &c;
        });
        return found;
    }

    void rest() {
        for (int i = 0; i < 20 * 240; ++i) {
            const bool ready = std::all_of(bots.begin(), bots.end(), [&](const auto& bot) {
                const Player& p = player(*bot);
                const auto& stats = service<IUnitStats>();
                const bool mana = stats.power_type(p) != PowerType::mana || stats.power(p) * 10 >= stats.max_power(p) * 9;
                return alive(*bot) && health(p) > 0.95 && mana;
            });
            if (ready || !enemies().empty()) return;
            step(std::nullopt, 0.0f);
        }
    }

    // Whoever stands closest to the way that is left, among those of the packs.
    Creature* next_in_the_way(const Point& goal) {
        const Player& me = player(*bots[0]);
        const auto& to_goal = field(goal.x, goal.y);
        const auto [cx, cy] = ground.nearest(me.position.x, me.position.y);
        std::vector<Point> way;
        for (int x = cx, y = cy; to_goal[ground.index(x, y)] > 0.0f && to_goal[ground.index(x, y)] < kFar;) {
            way.push_back({static_cast<float>(x) * kCell, static_cast<float>(y) * kCell});
            int bx = x, by = y;
            for (int dy = -1; dy <= 1; ++dy) {
                for (int dx = -1; dx <= 1; ++dx) {
                    if (!ground.fits(x + dx, y + dy) || (dx != 0 && dy != 0 && (!ground.fits(x + dx, y) || !ground.fits(x, y + dy)))) continue;
                    if (to_goal[ground.index(x + dx, y + dy)] < to_goal[ground.index(bx, by)]) {
                        bx = x + dx;
                        by = y + dy;
                    }
                }
            }
            if (bx == x && by == y) break;
            x = bx;
            y = by;
        }
        Creature* best = nullptr;
        std::size_t best_at = way.size();
        world().for_each_creature([&](Creature& c) {
            if (c.position.map_id != map_id || !service<IUnitStats>().is_alive(c) || !service<ICombat>().can_attack(me, c)) return;
            if (std::any_of(dungeon.bosses.begin(), dungeon.bosses.end(), [&](const s25::Boss& b) { return b.spot.entry == c.entry; })) return;
            for (std::size_t i = 0; i < best_at; i += 2) {
                if (std::hypot(way[i].x - c.position.x, way[i].y - c.position.y) > 8.0f) continue;
                const auto [ex, ey] = ground.nearest(c.position.x, c.position.y);
                const auto& near = field(way[i].x, way[i].y);
                if (near[ground.index(ex, ey)] > 10.0f) continue;  // on the other side of a wall
                best = &c;
                best_at = i;
                break;
            }
        });
        return best;
    }

    bool fight_packs_to(const Point& goal, std::uint64_t limit) {
        while (now() < limit) {
            rest();
            if (!enemies().empty()) {
                while (!enemies().empty() && now() < limit) step(std::nullopt, 0.0f);
                continue;
            }
            const Creature* next = next_in_the_way(goal);
            if (!next) return true;
            const auto guid = next->guid();
            ++out.packs;
            const auto until = now() + 180'000;
            while (now() < until && enemies().empty()) {
                const Creature* c = world().find_creature(guid);
                if (!c || !service<IUnitStats>().is_alive(*c)) break;
                step(Point{c->position.x, c->position.y}, 1.5f);
            }
            while (now() < until && !enemies().empty()) step(std::nullopt, 0.0f);
        }
        return false;
    }

    void fight_boss(const s25::Boss& data, BossRun& run) {
        auto& creatures = service<ICreatures>();
        run.entry = data.spot.entry;
        run.name = creatures.info(data.spot.entry)->name;
        for (run.attempts = 1; run.attempts <= setup.max_attempts; ++run.attempts) {
            Creature* it = find(data.spot.entry);
            if (!it) throw std::runtime_error("dungeon_run: " + run.name + " is not there");
            const auto guid = it->guid();
            const Point home{it->position.x, it->position.y};
            // Everybody together before its room, and in.
            for (int i = 0; i < 20 * 120; ++i) {
                const Player& me = player(*bots[0]);
                const float left = field(home.x, home.y)[ground.index(ground.nearest(me.position.x, me.position.y).first, ground.nearest(me.position.x, me.position.y).second)];
                const bool together = std::all_of(bots.begin(), bots.end(), [&](const auto& bot) {
                    return std::hypot(player(*bot).position.x - me.position.x, player(*bot).position.y - me.position.y) < 4.0f;
                });
                if ((left < 16.0f && together) || !enemies().empty()) break;
                step(home, 15.0f);
            }
            rest();
            boss = guid;
            phase = 1;
            run.deaths_last = run.areas = run.areas_eaten = 0;
            run.seconds = 0;
            run.lowest_health = 1.0;
            run.damage.clear();
            run.dealt.clear();
            fight = &run;
            fight_started = 0;
            const auto limit = now() + 15 * 60'000;
            bool dead = false;
            while (now() < limit) {
                Creature* b = world().find_creature(guid);
                dead = !b || !service<IUnitStats>().is_alive(*b);
                if (dead) break;
                const bool on = creatures.in_combat(*b);
                if (on && fight_started == 0) fight_started = now();
                if (!on && fight_started != 0) break;  // it went back to its place
                run.health_left = health(*b);
                step(Point{b->position.x, b->position.y}, 1.0f);
            }
            if (fight_started != 0) run.seconds = static_cast<double>(now() - fight_started) / 1000.0;
            fight = nullptr;
            boss = {};
            if (setup.verbose) std::cout << run.name << ": " << (dead ? "won" : "lost") << " after " << run.seconds << " s\n";
            for (int i = 0; i < 20 * 20 && (!enemies().empty() || !std::all_of(bots.begin(), bots.end(), [&](const auto& bot) { return alive(*bot); })); ++i) {
                step(std::nullopt, 0.0f);
            }
            if (dead) {
                run.won = true;
                run.health_left = 0;
                return;
            }
        }
        run.attempts = setup.max_attempts;
    }

    // Straight to a boss: those before it die on their own, and there is nobody else.
    void skip_to(int number) {
        std::vector<ObjectGuid> gone;
        world().for_each_creature([&](Creature& c) {
            const bool is_boss = std::any_of(dungeon.bosses.begin(), dungeon.bosses.end(), [&](const s25::Boss& b) { return b.spot.entry == c.entry; });
            if (c.position.map_id == map_id && !is_boss) gone.push_back(c.guid());
        });
        for (const auto guid : gone) service<ICreatures>().despawn(guid);
        std::string at = "start";
        for (int i = 0; i + 1 < number; ++i) {
            const auto& b = dungeon.bosses[static_cast<std::size_t>(i)];
            Creature* c = find(b.spot.entry);
            service<ICombat>().deal_damage(player(*bots[0]), *c, 1'000'000'000, DamageSchool::holy, 0, false, true);
            if (!b.checkpoint.empty()) at = b.checkpoint;
            tw->advance(milliseconds(500));
        }
        const auto mark = service<ITerrain>().mark("", at, map_id);
        for (auto& bot : bots) {
            service<IVisibility>().relocate(player(*bot), *mark);
            bot->last = {mark->x, mark->y};
        }
        tw->advance(milliseconds(6000), milliseconds(500));  // out of combat
    }

    DungeonRunResult run() {
        enter();
        if (!out.entered) return out;
        const auto started = now();
        if (setup.only_boss != 0) skip_to(setup.only_boss);
        step(std::nullopt, 0.0f);
        for (std::size_t i = 0; i < dungeon.bosses.size(); ++i) {
            if (setup.only_boss != 0 && static_cast<int>(i) + 1 != setup.only_boss) continue;
            const auto& data = dungeon.bosses[i];
            const Creature* it = find(data.spot.entry);
            if (!it) break;
            if (setup.only_boss == 0) fight_packs_to({it->position.x, it->position.y}, now() + 40 * 60'000);
            out.bosses.emplace_back();
            fight_boss(data, out.bosses.back());
            if (!out.bosses.back().won) break;
        }
        out.seconds = static_cast<double>(now() - started) / 1000.0;
        out.finished = out.bosses.size() == (setup.only_boss != 0 ? 1 : dungeon.bosses.size()) && out.bosses.back().won;
        return out;
    }
};

}  // namespace

DungeonRunResult run_dungeon(const DungeonRunSetup& setup) {
    Runner runner(setup);
    return runner.run();
}

}  // namespace tf::test
