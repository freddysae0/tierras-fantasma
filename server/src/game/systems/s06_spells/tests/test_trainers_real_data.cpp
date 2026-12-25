// S52 of odd/tasks/calidad-del-juego.md: the weapons instructors of the
// villages (creatures 104 and 114) teach each player the spells of their own
// class. With the real content: the other trainer tests bring their own data
// and never saw that the real instructors pointed to lists that do not exist.
#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s06_spells.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s11_money.hpp"
#include "game/systems/s06_spells/spell_data.hpp"
#include "tests/support/test_world.hpp"
#include "tests/tf_test.hpp"

#include <filesystem>
#include <fstream>
#include <functional>
#include <random>

using namespace tf;
using nlohmann::json;

namespace {

struct Offer {
    std::uint32_t spell_id = 0, cost = 0;
    std::uint8_t required_level = 0, state = 0;
};

constexpr auto code(TrainerSpellState s) { return static_cast<std::uint8_t>(s); }
constexpr auto code(TrainerBuyResult r) { return static_cast<std::uint8_t>(r); }

// "Quiero aprender": greets the NPC and picks the trainer option of its menu.
bool choose_trainer_option(test::TestWorld& tw, test::FakeClient& client, ObjectGuid npc) {
    client.send(Opcode::CMSG_GOSSIP_HELLO, [&](ByteBuffer& b) { b.write_u64(npc.raw); });
    tw.tick();
    auto menu = client.expect(Opcode::SMSG_GOSSIP_MENU);
    if (!menu) return false;
    menu->payload.read_u64();
    menu->payload.read_string();
    const auto count = menu->payload.read_u8().value_or(0);
    for (int i = 0; i < count; ++i) {
        const auto index = menu->payload.read_u8().value_or(0);
        const auto action = menu->payload.read_u8().value_or(0);
        menu->payload.read_string();
        if (action != static_cast<std::uint8_t>(GossipAction::GOSSIP_ACTION_OPEN_TRAINER)) continue;
        client.send(Opcode::CMSG_GOSSIP_SELECT_OPTION, [&](ByteBuffer& b) {
            b.write_u64(npc.raw);
            b.write_u8(index);
        });
        tw.tick();
        return client.count(Opcode::SMSG_GOSSIP_FAILED) == 0;
    }
    return false;
}

std::vector<Offer> ask_list(test::TestWorld& tw, test::FakeClient& client, ObjectGuid npc) {
    client.send(Opcode::CMSG_TRAINER_LIST, [&](ByteBuffer& b) { b.write_u64(npc.raw); });
    tw.tick();
    std::vector<Offer> offers;
    auto list = client.expect(Opcode::SMSG_TRAINER_LIST);
    if (!list) return offers;
    TF_CHECK_EQ(list->payload.read_u64().value_or(0), npc.raw);
    offers.resize(list->payload.read_u8().value_or(0));
    for (auto& o : offers) {
        o.spell_id = list->payload.read_u32().value_or(0);
        o.cost = list->payload.read_u32().value_or(0);
        o.required_level = list->payload.read_u8().value_or(0);
        o.state = list->payload.read_u8().value_or(255);
    }
    return offers;
}

std::uint8_t buy(test::TestWorld& tw, test::FakeClient& client, ObjectGuid npc, std::uint32_t spell_id) {
    client.send(Opcode::CMSG_TRAINER_BUY_SPELL, [&](ByteBuffer& b) {
        b.write_u64(npc.raw);
        b.write_u32(spell_id);
    });
    tw.tick();
    auto result = client.expect(Opcode::SMSG_TRAINER_BUY_RESULT);
    if (!result || result->payload.read_u32().value_or(0) != spell_id) return 255;
    return result->payload.read_u8().value_or(255);
}

// The server refuses to cast what the character has not learned.
bool refused_as_unknown(test::TestWorld& tw, test::FakeClient& client, Player& player, std::uint32_t spell_id) {
    client.expect(Opcode::SMSG_SPELL_FAILED);
    client.send(Opcode::CMSG_CAST_SPELL, [&](ByteBuffer& b) {
        b.write_u32(1);
        b.write_u32(spell_id);
        b.write_u64(player.guid().raw);
        b.write_f32(player.position.x);
        b.write_f32(player.position.y);
    });
    tw.tick();
    auto failed = client.expect(Opcode::SMSG_SPELL_FAILED);
    if (!failed) return false;
    failed->payload.read_u64();
    failed->payload.read_u32();
    failed->payload.read_u32();
    return failed->payload.read_u8() == static_cast<std::uint8_t>(SpellFailReason::SPELL_FAILED_NOT_KNOWN);
}

std::int64_t saved(test::TestWorld& tw, const std::string& sql, const Player& player) {
    auto query = tw.characters_db().prepare(sql);
    query.bind(1, static_cast<std::int64_t>(player.guid().counter()));
    return query.step() ? query.column_int(0) : -1;
}

// Boots 06 and 08 with a copy of the real content changed by `change`.
bool boots_with(const std::string& file, const std::function<void(json&)>& change) {
    namespace fs = std::filesystem;
    const auto dir = fs::temp_directory_path() / ("tf_s52_" + std::to_string(std::random_device{}()));
    fs::create_directories(dir);
    for (const char* system : {"s06_spells", "s08_creatures"})
        fs::copy(fs::path(TF_DATA_DIR) / system, dir / system, fs::copy_options::recursive);
    json data;
    {
        std::ifstream in(dir / file);
        data = json::parse(in);
    }
    change(data);
    std::ofstream(dir / file) << data.dump();
    bool ok = false;
    {
        test::TestWorld tw({"s06_spells", "s08_creatures"}, "World.DataDir = " + dir.generic_string() + "\n");
        ok = tw.installed_ok();
    }
    fs::remove_all(dir);
    return ok;
}

json& row(json& rows, const char* key, std::uint32_t id) {
    for (auto& r : rows) {
        if (r.value(key, 0u) == id) return r;
    }
    rows.push_back({{key, id}});
    return rows.back();
}

}  // namespace

TF_TEST(trainers_real_instructors_teach_every_class_of_both_factions) {
    test::TestWorld tw({"*"});
    TF_CHECK(tw.installed_ok());
    auto* magic = tw.world().services().get<ISpells>();
    auto* creatures = tw.world().services().get<ICreatures>();
    auto* money = tw.world().services().get<IMoney>();

    spells::SpellBook book;
    std::vector<std::string> errors;
    ContentStore content(TF_DATA_DIR);
    for (const auto& file : content.list("s06_spells/spells")) book.add_file(*content.load(file), errors);

    std::uint32_t account = 1;
    for (const auto& [faction, entry] : {std::pair{Faction::seal, 104u}, std::pair{Faction::veil, 114u}}) {
        for (std::uint8_t class_id = 1; class_id <= 10; ++class_id) {
            auto client = tw.connect();
            Player& player = tw.spawn_player(client, {.name = "Alumno" + std::to_string(account), .class_id = class_id,
                                                      .level = 1, .faction = faction, .account_id = account});
            ++account;
            Position beside = player.position;
            beside.x += 2.0f;
            Creature* npc = creatures->spawn(entry, beside);
            TF_CHECK(npc != nullptr);
            if (!npc) return;
            const ObjectGuid guid = npc->guid();
            tw.tick();

            TF_CHECK(choose_trainer_option(tw, client, guid));
            auto offers = ask_list(tw, client, guid);
            TF_CHECK(!offers.empty());
            if (offers.empty()) continue;

            // Too young: the list says so, and the server does not sell.
            for (const auto& o : offers) {
                TF_CHECK(o.required_level > 1);
                TF_CHECK_EQ(o.state, code(TrainerSpellState::TRAINER_SPELL_LEVEL_TOO_LOW));
                const auto* spell = book.find(o.spell_id);
                TF_CHECK(spell && spell->class_id == class_id);
            }
            const auto first = offers.front();
            TF_CHECK_EQ(buy(tw, client, guid, first.spell_id), code(TrainerBuyResult::TRAINER_BUY_LEVEL_TOO_LOW));

            // Old enough for all of it, but penniless.
            player.level = 60;
            const auto purse = money->money(player);
            if (purse > 0) money->modify_money(player, -static_cast<std::int64_t>(purse), MoneyReason::training);
            TF_CHECK_EQ(buy(tw, client, guid, first.spell_id), code(TrainerBuyResult::TRAINER_BUY_NOT_ENOUGH_MONEY));
            TF_CHECK(!magic->knows_spell(player, first.spell_id));
            TF_CHECK(refused_as_unknown(tw, client, player, first.spell_id));

            // With the exact price of everything: learns it all and is charged.
            std::int64_t total = 0;
            for (const auto& o : offers) total += o.cost;
            money->modify_money(player, total, MoneyReason::training);
            auto left = static_cast<std::uint64_t>(total);
            for (const auto& o : offers) {
                tw.advance(std::chrono::milliseconds(200));  // the request limit of the opcode
                TF_CHECK_EQ(buy(tw, client, guid, o.spell_id), code(TrainerBuyResult::TRAINER_BUY_OK));
                left -= o.cost;
                TF_CHECK_EQ(money->money(player), left);
                TF_CHECK(magic->knows_spell(player, o.spell_id));
            }
            TF_CHECK(!refused_as_unknown(tw, client, player, first.spell_id));
            tw.advance(std::chrono::milliseconds(1000));  // the request limit of the opcode
            for (const auto& o : ask_list(tw, client, guid)) TF_CHECK_EQ(o.state, code(TrainerSpellState::TRAINER_SPELL_KNOWN));

            // Saved, spells and money together.
            bool ok = false;
            tw.world().characters().save(player, [&](bool result) { ok = result; });
            TF_CHECK(ok);
            TF_CHECK_EQ(saved(tw, "SELECT COUNT(*) FROM character_spell WHERE character_guid = ?1 AND source = 'TRAINER'", player),
                        static_cast<std::int64_t>(offers.size()));
            TF_CHECK_EQ(saved(tw, "SELECT money FROM character_money WHERE character_guid = ?1", player), std::int64_t{0});
        }
    }
}

// S60: the menu refuses them, but a tampered client can skip the menu.
TF_TEST(trainers_neither_the_dead_nor_the_other_faction_learn_without_the_menu) {
    test::TestWorld tw({"*"});
    TF_CHECK(tw.installed_ok());
    auto* creatures = tw.world().services().get<ICreatures>();
    auto* money = tw.world().services().get<IMoney>();

    std::uint32_t account = 1;
    for (const bool dead : {false, true}) {
        auto client = tw.connect();
        Player& player = tw.spawn_player(client, {.name = "Intruso" + std::to_string(account), .class_id = 1, .level = 20,
                                                  .faction = dead ? Faction::seal : Faction::veil, .account_id = account});
        ++account;
        money->modify_money(player, 1'000'000, MoneyReason::training);
        Position beside = player.position;
        beside.x += 2.0f;
        Creature* npc = creatures->spawn(104, beside);  // the instructor of the Seal
        TF_CHECK(npc != nullptr);
        if (!npc) return;
        const ObjectGuid guid = npc->guid();
        tw.tick();
        std::uint32_t spell = 0;
        if (dead) {
            const auto offers = ask_list(tw, client, guid);
            TF_CHECK(!offers.empty());  // alive, it can
            if (offers.empty()) return;
            spell = offers.front().spell_id;
            tw.world().services().get<ICombat>()->deal_damage(*npc, player, 10'000'000, DamageSchool::physical, 0);
            TF_CHECK(!tw.world().services().get<IUnitStats>()->is_alive(player));
            tw.advance(std::chrono::milliseconds(1000));  // the request limit of the opcode
        } else {
            spells::SpellBook book;
            std::vector<std::string> errors;
            ContentStore content(TF_DATA_DIR);
            for (const auto& file : content.list("s06_spells/spells")) book.add_file(*content.load(file), errors);
            book.add_trainers(*content.load("s06_spells/trainers.json"), errors);
            const auto* trainer = book.trainer(creatures->info(104)->trainer_id, 1);
            TF_CHECK(trainer && !trainer->spells.empty());
            if (!trainer || trainer->spells.empty()) return;
            spell = trainer->spells.front().spell_id;
        }
        const auto purse = money->money(player);
        TF_CHECK(ask_list(tw, client, guid).empty());
        TF_CHECK_EQ(buy(tw, client, guid, spell), code(TrainerBuyResult::TRAINER_BUY_NOT_AVAILABLE));
        TF_CHECK_EQ(money->money(player), purse);
        TF_CHECK(!tw.world().services().get<ISpells>()->knows_spell(player, spell));
    }
}

TF_TEST(trainers_a_creature_with_a_trainer_id_without_list_stops_the_start) {
    const std::string creatures = "s08_creatures/creature_templates.json";
    const std::string trainers = "s06_spells/trainers.json";
    TF_CHECK(boots_with(creatures, [](json&) {}));  // the copy itself is fine
    TF_CHECK(!boots_with(creatures, [](json& d) { row(d["templates"], "entry", 104)["trainer_id"] = 999; }));
    // A list for one class with nothing to teach.
    TF_CHECK(!boots_with(trainers, [](json& d) { row(d["trainers"], "trainer_id", 3)["spells"] = json::array(); }));
    // A class whose spells nobody teaches: the village instructor would have nothing for it.
    TF_CHECK(!boots_with(trainers, [](json& d) { d["trainers"].erase(2); }));
}
