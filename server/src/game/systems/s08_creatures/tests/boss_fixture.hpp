// A boss with the script that the test writes, and players around it. The data
// is the real one plus entry 9000 (the boss) in a folder of the test.
#pragma once

#include "game/core/contracts/s06_spells.hpp"
#include "game/core/contracts/s14_chat.hpp"
#include "game/systems/s08_creatures/tests/creatures_fakes.hpp"
#include "tests/support/temp_dir.hpp"

#include <nlohmann/json.hpp>

#include <deque>
#include <filesystem>
#include <fstream>
#include <string>
#include <utility>
#include <vector>

namespace tf::s08::test {

constexpr std::uint32_t kBoss = 9000;
constexpr std::uint32_t kAdd = 1;  // Lobo gris

// `fields` go over the template of the boss (or of a caster without script).
inline std::string boss_config(const std::string& name, const nlohmann::json& script, const nlohmann::json& fields = nlohmann::json::object()) {
    namespace fs = std::filesystem;
    const auto dir = tf::test::temp_dir(name);
    fs::copy(TF_DATA_DIR, dir, fs::copy_options::recursive | fs::copy_options::overwrite_existing);
    const auto path = dir / "s08_creatures" / "creature_templates.json";
    nlohmann::json templates;
    std::ifstream(path) >> templates;
    nlohmann::json boss = {{"entry", kBoss},    {"name", "Capitán de prueba"}, {"level_min", 20}, {"level_max", 20},
                           {"rank", 3},         {"faction", "HOSTILE"},        {"type", "UNDEAD"}, {"combat_radius", 0.5},
                           {"leash_radius", 25}, {"sprite_key", "mob.wolf"}};
    boss.update(fields);
    if (!script.is_null()) {
        boss["script"] = "prueba";
        fs::create_directories(dir / "s08_creatures" / "scripts");
        std::ofstream(dir / "s08_creatures" / "scripts" / "prueba.json") << script.dump();
    }
    templates["templates"].push_back(boss);
    std::ofstream(path) << templates.dump();
    return "World.DataDir = " + dir.generic_string() + "\n";
}

class ScriptedSpells final : public ISpells {
public:
    struct Cast { ObjectGuid caster; std::uint32_t spell_id; ObjectGuid target; };
    std::vector<Cast> casts;
    std::set<std::uint64_t> casting;                        // with a cast bar now
    bool castable = true;
    std::set<std::pair<std::uint64_t, std::uint32_t>> auras;

    bool cast(Entity& caster, std::uint32_t spell_id, ObjectGuid target) override {
        if (castable) casts.push_back({caster.guid(), spell_id, target});
        return castable;
    }
    bool apply_aura(Entity& target, std::uint32_t spell_id, ObjectGuid, std::uint32_t) override {
        return auras.emplace(target.guid().raw, spell_id).second;
    }
    void remove_aura(Entity& target, std::uint32_t spell_id) override { auras.erase({target.guid().raw, spell_id}); }
    bool has_aura(const Entity& target, std::uint32_t spell_id) const override { return auras.contains({target.guid().raw, spell_id}); }
    bool knows_spell(const Player&, std::uint32_t) const override { return false; }
    void learn_spell(Player&, std::uint32_t) override {}
    std::int32_t aura_stat_modifier(const Entity&, std::uint8_t) const override { return 0; }
    bool is_casting(const Entity& unit) const override { return casting.contains(unit.guid().raw); }
    void interrupt_cast(Entity& unit) override { casting.erase(unit.guid().raw); }
};

class FakeChat final : public IChat {
public:
    std::vector<std::string> said;
    void send_system(Player&, std::string_view) override {}
    void broadcast_system(std::string_view, Faction) override {}
    bool is_muted(const Player&) const override { return false; }
    void creature_say(const Creature&, std::string_view name, std::string_view text, bool yell) override {
        said.push_back(std::string(name) + (yell ? "! " : ": ") + std::string(text));
    }
};

struct GroundZonePacket {
    std::uint32_t zone_id = 0, spell_id = 0, warn_ms = 0, active_ms = 0;
    std::uint64_t caster = 0;
    GroundShape shape{};
    GroundStyle style{};
    float x = 0, y = 0, size_a = 0, size_b = 0, angle = 0;
    std::vector<std::pair<std::int32_t, std::int32_t>> tiles;
};

inline GroundZonePacket read_zone(Packet& packet) {
    auto& b = packet.payload;
    GroundZonePacket z;
    z.zone_id = b.read_u32().value();
    z.caster = b.read_u64().value();
    z.spell_id = b.read_u32().value();
    z.shape = static_cast<GroundShape>(b.read_u8().value());
    z.style = static_cast<GroundStyle>(b.read_u8().value());
    z.x = b.read_f32().value();
    z.y = b.read_f32().value();
    z.size_a = b.read_f32().value();
    z.size_b = b.read_f32().value();
    z.angle = b.read_f32().value();
    z.warn_ms = b.read_u32().value();
    z.active_ms = b.read_u32().value();
    const auto count = b.read_u8().value();
    for (int i = 0; i < count; ++i) {
        const auto x = b.read_i32().value();
        z.tiles.emplace_back(x, b.read_i32().value());
    }
    return z;
}

struct BossFixture : Fixture {
    std::shared_ptr<ScriptedSpells> spells = std::make_shared<ScriptedSpells>();
    std::shared_ptr<FakeChat> chat = std::make_shared<FakeChat>();
    std::deque<tf::test::FakeClient> clients;
    std::vector<Player*> players;
    Creature* boss = nullptr;

    BossFixture(const std::string& name, const nlohmann::json& script, const nlohmann::json& fields = nlohmann::json::object())
        : Fixture(boss_config(name, script, fields)) {
        tw.world().services().provide<ISpells>(spells);
        tw.world().services().provide<IChat>(chat);
        tw.tick();
        boss = service().spawn(kBoss, {0, 50.5f, 50.5f, Facing::south});
    }

    Player& add(float x, float y) {
        clients.push_back(tw.connect());
        const auto n = static_cast<std::uint32_t>(clients.size());
        players.push_back(&tw.spawn_player(clients.back(), {.name = "Jugadora" + std::string(1, static_cast<char>('a' + n)), .level = 20,
                                                            .position = {0, x, y, Facing::south}, .account_id = n}));
        return *players.back();
    }
    // The first player hits it. The first tick of the fight still has to come.
    void pull() {
        combat->add_threat(*boss, *players.front(), 5.0f);
        tw.world().events().publish(DamageDealt{players.front()->guid(), boss->guid(), 5, DamageSchool::physical, 0, false});
    }
    void boss_health(std::uint32_t pct) {
        auto& unit = stats->unit(*boss);
        unit.health = unit.max * pct / 100;
    }
    std::size_t hits_on(const Player& player) const {
        return static_cast<std::size_t>(std::count_if(combat->hits.begin(), combat->hits.end(), [&](const auto& h) { return h.victim == player.guid(); }));
    }
    std::vector<GroundZonePacket> zones(std::size_t client) {
        std::vector<GroundZonePacket> out;
        while (auto packet = clients[client].expect(Opcode::SMSG_GROUND_ZONE)) out.push_back(read_zone(*packet));
        return out;
    }
    std::size_t adds() {
        std::size_t n = 0;
        tw.world().for_each_creature([&](Creature& c) { n += c.entry == kAdd && std::hypot(c.position.x - 50, c.position.y - 50) < 45 ? 1 : 0; });
        return n;
    }
};

}  // namespace tf::s08::test
