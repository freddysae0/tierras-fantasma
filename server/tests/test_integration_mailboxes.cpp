// The mailboxes of the world (docs/sistemas/11 and 08): each drawn mailbox of the
// capitals, towns and starting settlements has an NPC that opens the mail, and a
// letter is read and emptied there from beginning to end, with every system.
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/core/contracts/s11_mail.hpp"
#include "game/core/contracts/s11_money.hpp"
#include "game/systems/s08_creatures/creatures.hpp"
#include "game/systems/s11_economy/economy.hpp"
#include "game/systems/s22_worldgen/tests/worldgen_test_helpers.hpp"
#include "tests/tf_test.hpp"

#include <cmath>
#include <iostream>
#include <string>
#include <vector>

using namespace tf;
using tf::test::TestWorld;

namespace {

constexpr std::uint16_t kMailboxObject = 313;  // shared/data/world_objects.json
constexpr float kReach = 3.0f;                 // Economy.MailboxRange
constexpr std::uint32_t kItem = 300;

std::vector<PointOfInterest> places_with_mail(const ITerrain& terrain) {
    std::vector<PointOfInterest> out;
    for (const auto kind : {PoiKind::start_location, PoiKind::capital, PoiKind::town}) {
        for (const auto& poi : terrain.points_of_interest(0, kind)) out.push_back(poi);
    }
    return out;
}

// The mailboxes drawn inside a place.
std::vector<worldgen::ChunkObject> drawn_mailboxes(const worldgen::WorldTerrain& terrain, const PointOfInterest& place) {
    std::vector<worldgen::ChunkObject> out;
    const int cx = worldgen::chunk_of(place.x), cy = worldgen::chunk_of(place.y);
    for (int y = cy - 2; y <= cy + 2; ++y) {
        for (int x = cx - 2; x <= cx + 2; ++x) {
            for (const auto& object : terrain.generator().generate_chunk(x, y).objects) {
                if (object.kind != kMailboxObject) continue;
                const auto at = terrain.place_at(0, object.x, object.y);
                if (at && at->key == place.key) out.push_back(object);
            }
        }
    }
    return out;
}

ByteBuffer payload_of(const Packet& packet) { return ByteBuffer(std::span(packet.payload.data())); }

}  // namespace

TF_TEST(mailboxes_stand_by_every_drawn_one_of_capitals_towns_and_starts) {
    TestWorld tw({"s08_creatures", "s22_worldgen"});
    TF_CHECK(tw.installed_ok());
    const auto& terrain = worldgen::test::terrain_of(tw);
    const auto& creatures = *static_cast<s08::CreaturesService*>(tw.world().services().get<ICreatures>());
    const auto points = creatures.generate_spawn_points();
    const auto places = places_with_mail(terrain);
    TF_CHECK(places.size() > 16);  // 8 starts, 8 capitals and the towns
    for (const auto& place : places) {
        const auto drawn = drawn_mailboxes(terrain, place);
        int usable = 0;
        for (const auto& object : drawn) {
            for (const auto& point : points) {
                const auto* info = creatures.info(point.entry);
                if ((info->npc_flags & static_cast<std::uint32_t>(NpcFlag::mailbox)) == 0) continue;
                if (std::hypot(point.position.x - object.x, point.position.y - object.y) > kReach) continue;
                ++usable;
                TF_CHECK(point.movement == s08::MovementType::idle);
                TF_CHECK(info->template_faction == static_cast<std::uint8_t>(CreatureFactionCode::neutral_passive));
                TF_CHECK(has_extra_flag(*info, CreatureFlagExtra::civilian) && has_extra_flag(*info, CreatureFlagExtra::no_xp) &&
                         has_extra_flag(*info, CreatureFlagExtra::no_loot));
                // On the drawing itself: its name hangs from it, and that is where the player clicks.
                TF_CHECK_EQ(point.position.x, object.x);
                TF_CHECK_EQ(point.position.y, object.y);
            }
        }
        if (drawn.empty() || usable != static_cast<int>(drawn.size())) {
            std::cerr << "    " << place.key << ": " << drawn.size() << " drawn, " << usable << " usable\n";
        }
        TF_CHECK(!drawn.empty());
        TF_CHECK_EQ(usable, static_cast<int>(drawn.size()));
    }
}

TF_TEST(mailboxes_a_letter_with_an_item_and_money_from_beginning_to_end) {
    TestWorld tw({"*"});
    TF_CHECK(tw.installed_ok());
    const auto* terrain = tw.world().services().get<ITerrain>();
    auto* mail = tw.world().services().get<IMail>();
    auto* money = tw.world().services().get<IMoney>();
    auto* inventory = tw.world().services().get<IInventory>();
    auto* combat = tw.world().services().get<ICombat>();
    TF_CHECK(terrain && mail && money && inventory && combat);
    if (!terrain || !mail || !money || !inventory || !combat) return;

    std::uint8_t number = 0;
    for (const auto& [race, faction] : {std::pair{std::uint8_t{1}, Faction::seal}, std::pair{std::uint8_t{5}, Faction::veil}}) {
        const auto start = terrain->start_location(race);
        TF_CHECK(start.has_value());
        const auto at = start ? terrain->mark(start->key, "mailbox") : std::nullopt;
        TF_CHECK(at.has_value());
        if (!at) continue;
        auto client = tw.connect();
        Player& player = tw.spawn_player(client, {.name = "Cartero" + std::string(1, static_cast<char>('A' + number)),
                                                  .race_id = race,
                                                  .faction = faction,
                                                  .position = {0, at->x + 1.0f, at->y, Facing::south},
                                                  .account_id = ++number});
        tw.tick();
        Creature* box = nullptr;
        tw.world().for_each_creature([&](Creature& c) {
            if (s11::usable_npc(tw.world(), player, c.guid().raw, NpcFlag::mailbox, kReach, false)) box = &c;
        });
        TF_CHECK(box != nullptr);
        if (!box) continue;
        TF_CHECK(!combat->can_attack(player, *box));

        const auto coins = money->money(player);
        const auto items = inventory->count_item(player, kItem);
        TF_CHECK(mail->send_system_mail({player.guid(), MailKind::system, "mail.loot_overflow", "", 1250, {{kItem, 2}}, 0}));
        tw.tick();
        TF_CHECK(client.expect(Opcode::SMSG_NEW_MAIL).has_value());

        const auto box_guid = box->guid().raw;
        client.send(Opcode::CMSG_GET_MAIL_LIST, [&](ByteBuffer& b) { b.write_u64(box_guid); });
        tw.tick();
        const auto list = client.expect(Opcode::SMSG_MAIL_LIST);
        TF_CHECK(list.has_value());
        if (!list) continue;
        auto b = payload_of(*list);
        TF_CHECK_EQ(b.read_u8().value_or(0), 1u);
        const auto mail_id = b.read_u64().value_or(0);
        b.read_u8();
        b.read_u64();
        TF_CHECK_EQ(b.read_string().value_or(""), std::string("mail.loot_overflow"));
        b.read_string();
        TF_CHECK_EQ(b.read_u64().value_or(0), 1250u);
        b.read_u32();
        b.read_u8();
        TF_CHECK_EQ(b.read_u8().value_or(0), 1u);
        TF_CHECK_EQ(b.read_u64().value_or(0), mail_id);
        const auto attachment = b.read_u64().value_or(0);

        auto ask = [&](Opcode opcode) {
            client.send(opcode, [&](ByteBuffer& out) {
                out.write_u32(1);
                out.write_u64(box_guid);
                out.write_u64(mail_id);
                if (opcode == Opcode::CMSG_MAIL_TAKE_ITEM) out.write_u64(attachment);
            });
            tw.tick();
            const auto answer = client.expect(Opcode::SMSG_MAIL_RESULT);
            if (!answer) return static_cast<MailResult>(0xFF);
            auto in = payload_of(*answer);
            in.read_u32();
            in.read_u8();
            return static_cast<MailResult>(in.read_u8().value_or(0xFF));
        };
        TF_CHECK(ask(Opcode::CMSG_MAIL_TAKE_ITEM) == MailResult::MAIL_OK);
        TF_CHECK(ask(Opcode::CMSG_MAIL_TAKE_MONEY) == MailResult::MAIL_OK);
        TF_CHECK(ask(Opcode::CMSG_MAIL_DELETE) == MailResult::MAIL_OK);
        TF_CHECK_EQ(inventory->count_item(player, kItem), items + 2);
        TF_CHECK_EQ(money->money(player), coins + 1250);
    }
}
