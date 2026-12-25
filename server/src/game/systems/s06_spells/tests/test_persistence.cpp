// S7: character_spell, character_talent and character_aura (case 17).
#include "game/systems/s06_spells/spells.hpp"
#include "game/systems/s06_spells/tests/spells_fixture.hpp"

#include <map>

using namespace tf;
using namespace tf::test;
using namespace tf::test::s06;
using std::chrono::milliseconds;

namespace {

// Saves, leaves and comes back as 02 does; `client` receives the login packets.
Player& relog(SpellsWorld& sw, Player& p, FakeClient& client) {
    auto& world = sw.tw.world();
    const ObjectGuid guid = p.guid();
    world.characters().save(p);
    world.remove_player(guid);
    std::vector<CharacterPart::Apply> applies;
    world.characters().load(guid, [&](bool ok, std::vector<CharacterPart::Apply> a) {
        TF_CHECK(ok);
        applies = std::move(a);
    });
    auto fresh = std::make_unique<Player>(guid);
    fresh->session_id = client.session().id();
    fresh->class_id = 7;
    fresh->race_id = 1;
    fresh->level = 10;
    Player& back = world.add_player(std::move(fresh));
    for (auto& apply : applies) apply(back);
    world.events().publish(PlayerEnteredWorld{guid, false});
    return back;
}

// Cooldowns of the spellbook the client receives: spell -> ms left.
std::map<std::uint32_t, std::uint32_t> cooldowns_received(FakeClient& client) {
    std::map<std::uint32_t, std::uint32_t> out;
    auto packet = client.expect(Opcode::SMSG_SPELLBOOK);
    if (!packet) return out;
    auto& b = packet->payload;
    for (int n = b.read_u8().value_or(0); n > 0; --n) b.read_u32();
    for (int n = b.read_u8().value_or(0); n > 0; --n) {
        const auto id = b.read_u32().value_or(0);
        out[id] = b.read_u32().value_or(0);
    }
    return out;
}

constexpr auto kOnCooldown = SpellFailReason::SPELL_FAILED_ON_COOLDOWN;

}  // namespace

TF_TEST(spells_persist_spells_talents_and_auras_with_time_left_case_17) {
    SpellsWorld sw;
    auto client = sw.tw.connect();
    Player& p = sw.mage(client, "Aldara", 0.0f, 10);
    Creature& wolf = sw.creature(1.0f);
    auto& sp = sw.spells();
    sp.learn_spell(p, 122);
    client.send(Opcode::CMSG_LEARN_TALENT, [](ByteBuffer& b) {
        b.write_u8(0);
        b.write_u8(0);
    });
    sw.tw.tick();
    sp.apply_aura(p, 104, p.guid());        // 30 min buff
    sp.apply_aura(p, 107, wolf.guid());     // stun: never saved
    sw.tw.advance(milliseconds(8 * 60 * 1000), milliseconds(1000));  // 22 min left
    TF_CHECK(sp.has_aura(p, 104));

    bool saved = false;
    sw.tw.world().characters().save(p, [&](bool ok) { saved = ok; });
    TF_CHECK(saved);
    const ObjectGuid guid = p.guid();
    sw.tw.world().remove_player(guid);

    // Load into a fresh Player (as 02 does when the character logs in again).
    sw.tw.advance(milliseconds(60000), milliseconds(1000));  // offline time does not count
    std::vector<CharacterPart::Apply> applies;
    sw.tw.world().characters().load(guid, [&](bool ok, std::vector<CharacterPart::Apply> a) {
        TF_CHECK(ok);
        applies = std::move(a);
    });
    auto again = sw.tw.connect();
    auto fresh = std::make_unique<Player>(guid);
    fresh->session_id = again.session().id();
    fresh->class_id = 7;
    fresh->race_id = 1;
    fresh->level = 10;
    Player& back = sw.tw.world().add_player(std::move(fresh));
    for (auto& apply : applies) apply(back);

    TF_CHECK(sp.knows_spell(back, 122));
    TF_CHECK(sp.knows_spell(back, 100));
    TF_CHECK(sp.knows_spell(back, 117));  // talent spell
    TF_CHECK(!sp.has_aura(back, 107));
    const auto* state = back.get<spells::AuraState>();
    TF_CHECK(state != nullptr);
    if (state) {
        auto it = std::find_if(state->auras.begin(), state->auras.end(), [](const spells::Aura& a) { return a.spell->spell_id == 104; });
        TF_CHECK(it != state->auras.end());
        if (it != state->auras.end()) TF_CHECK_EQ(it->expires_at - sw.tw.world().now_ms(), 22u * 60u * 1000u);
    }
    TF_CHECK_EQ(sp.aura_stat_modifier(back, static_cast<std::uint8_t>(Stat::stamina)), 10);
}

// 05, decision 20: leaving and coming back does not end the long cooldowns.
TF_TEST(spells_long_cooldowns_survive_leaving) {
    SpellsWorld sw;
    auto client = sw.tw.connect();
    Player& p = sw.mage(client, "Aldara", 0.0f, 10);
    auto& sp = sw.spells();
    TF_CHECK(!sp.try_cast(p, 114, {}));  // 2 min of its own
    TF_CHECK(!sp.try_cast(p, 161, {}));  // 2 min shared with 162 (potions)
    TF_CHECK(!sp.try_cast(p, 163, {}));  // 30 s: not kept
    sw.tw.advance(milliseconds(100000), milliseconds(1000));  // 20 s left: still counts

    auto again = sw.tw.connect();
    Player& back = relog(sw, p, again);
    TF_CHECK(sp.try_cast(back, 114, {}) == kOnCooldown);
    TF_CHECK(sp.try_cast(back, 161, {}) == kOnCooldown);
    TF_CHECK(sp.try_cast(back, 162, {}) == kOnCooldown);
    TF_CHECK(!sp.try_cast(back, 163, {}));

    const auto received = cooldowns_received(again);
    for (const std::uint32_t id : {114u, 161u, 162u}) {
        const auto it = received.find(id);
        TF_CHECK(it != received.end());
        if (it != received.end()) TF_CHECK(it->second > 15000 && it->second <= 21000);
    }

    sw.tw.advance(milliseconds(21000), milliseconds(1000));
    TF_CHECK(!sp.try_cast(back, 114, {}));
    TF_CHECK(!sp.try_cast(back, 162, {}));
}

// They end by the clock on the wall: the time out of the game counts.
TF_TEST(spells_saved_cooldowns_run_while_offline) {
    SpellsWorld sw;
    auto client = sw.tw.connect();
    Player& p = sw.mage(client, "Aldara", 0.0f, 10);
    auto& sp = sw.spells();
    TF_CHECK(!sp.try_cast(p, 114, {}));
    TF_CHECK(!sp.try_cast(p, 161, {}));
    auto& db = sw.tw.characters_db();
    sw.tw.world().characters().save(p);
    db.prepare("CREATE TRIGGER two_minutes_later AFTER INSERT ON character_cooldown BEGIN"
               " UPDATE character_cooldown SET ready_at = NEW.ready_at - 121 WHERE rowid = NEW.rowid; END").run();
    auto again = sw.tw.connect();
    Player& back = relog(sw, p, again);
    TF_CHECK(!sp.try_cast(back, 114, {}));
    TF_CHECK(!sp.try_cast(back, 162, {}));

    sw.tw.world().characters().erase(back.guid());
    auto rows = db.prepare("SELECT COUNT(*) FROM character_cooldown");
    rows.step();
    TF_CHECK_EQ(rows.column_int(0), 0);
}
