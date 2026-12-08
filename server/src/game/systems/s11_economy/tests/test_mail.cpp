// System mail (R26, R30-R32). Cases 19, 21 and 22 of the spec.
#include "game/core/contracts/s11_mail.hpp"
#include "game/systems/s11_economy/tests/fakes.hpp"
#include "tests/tf_test.hpp"

using namespace tf;
using namespace tf::s11::test;

namespace {

struct MailFixture {
    EconomyWorld ew;
    test::FakeClient client = ew.tw.connect();
    Player& player = ew.tw.spawn_player(client);
    Creature& mailbox = ew.npc(7000, 2.0f);
    IMail& mail() { return *ew.tw.world().services().get<IMail>(); }

    std::uint64_t send_reward(std::uint64_t money, std::vector<MailAttachment> items) {
        TF_CHECK(mail().send_system_mail({player.guid(), MailKind::battle, "mail.breach_reward", "", money, std::move(items), 42}));
        return static_cast<std::uint64_t>(count_rows(ew.tw.characters_db(), "SELECT MAX(id) FROM mail"));
    }
    MailResult request(Opcode opcode, std::uint64_t mail_id, std::uint64_t attachment = 0) {
        client.send(opcode, [&](ByteBuffer& b) {
            b.write_u32(9);
            b.write_u64(mailbox.guid().raw);
            b.write_u64(mail_id);
            if (opcode == Opcode::CMSG_MAIL_TAKE_ITEM) b.write_u64(attachment);
        });
        ew.tw.tick();
        auto packet = client.expect(Opcode::SMSG_MAIL_RESULT);
        if (!packet) return static_cast<MailResult>(0xFF);
        auto b = payload_of(*packet);
        b.read_u32();
        b.read_u8();
        return static_cast<MailResult>(b.read_u8().value_or(0xFF));
    }
};

}  // namespace

TF_TEST(s11_mail_system_letter_arrives_without_postage) {  // case 19, R26
    MailFixture f;
    f.ew.money().modify_money(f.player, 100, MoneyReason::gm);
    f.send_reward(5000, {{kPotion, 2}});
    TF_CHECK(f.client.expect(Opcode::SMSG_NEW_MAIL).has_value());
    TF_CHECK_EQ(f.ew.money().money(f.player), 100u);  // no postage

    f.client.send(Opcode::CMSG_GET_MAIL_LIST, [&](ByteBuffer& b) { b.write_u64(f.mailbox.guid().raw); });
    f.ew.tw.tick();
    auto list = f.client.expect(Opcode::SMSG_MAIL_LIST);
    TF_CHECK(list.has_value());
    if (!list) return;
    auto b = payload_of(*list);
    TF_CHECK_EQ(b.read_u8().value_or(0), 1u);
    b.read_u64();
    TF_CHECK_EQ(b.read_u8().value_or(0), static_cast<std::uint8_t>(MailType::MAIL_BATTLE));
    TF_CHECK_EQ(b.read_u64().value_or(1), 0u);  // sender: the system
    TF_CHECK_EQ(b.read_string().value_or(""), std::string("mail.breach_reward"));
    b.read_string();
    TF_CHECK_EQ(b.read_u64().value_or(0), 5000u);
    b.read_u32();
    b.read_u8();
    TF_CHECK_EQ(b.read_u8().value_or(0), 1u);  // one attachment
}

TF_TEST(s11_mail_money_is_taken_only_once) {  // case 21, R31
    MailFixture f;
    const auto id = f.send_reward(5000, {});
    TF_CHECK(f.request(Opcode::CMSG_MAIL_TAKE_MONEY, id) == MailResult::MAIL_OK);
    TF_CHECK(f.request(Opcode::CMSG_MAIL_TAKE_MONEY, id) == MailResult::MAIL_NOT_FOUND);
    TF_CHECK_EQ(f.ew.money().money(f.player), 5000u);
    TF_CHECK(f.request(Opcode::CMSG_MAIL_DELETE, id) == MailResult::MAIL_OK);
}

TF_TEST(s11_mail_money_respects_the_cap) {  // R4
    MailFixture f;
    const auto id = f.send_reward(5000, {});
    f.ew.money().modify_money(f.player, static_cast<std::int64_t>(s11::kMaxMoney) - 100, MoneyReason::gm);
    TF_CHECK(f.request(Opcode::CMSG_MAIL_TAKE_MONEY, id) == MailResult::MAIL_MONEY_CAP);
    TF_CHECK_EQ(count_rows(f.ew.tw.characters_db(), "SELECT money FROM mail"), 5000);
}

TF_TEST(s11_mail_attachment_needs_room) {  // case 22, R30
    MailFixture f;
    const auto id = f.send_reward(0, {{kPotion, 2}});
    const auto attachment = static_cast<std::uint64_t>(count_rows(f.ew.tw.characters_db(), "SELECT id FROM mail_items"));
    f.ew.inventory->capacity = 1;
    TF_CHECK(f.request(Opcode::CMSG_MAIL_TAKE_ITEM, id, attachment) == MailResult::MAIL_INV_FULL);
    TF_CHECK_EQ(count_rows(f.ew.tw.characters_db(), "SELECT COUNT(*) FROM mail_items"), 1);
    TF_CHECK(f.request(Opcode::CMSG_MAIL_DELETE, id) == MailResult::MAIL_NOT_EMPTY);

    f.ew.inventory->capacity = 100;
    TF_CHECK(f.request(Opcode::CMSG_MAIL_TAKE_ITEM, id, attachment) == MailResult::MAIL_OK);
    TF_CHECK(f.request(Opcode::CMSG_MAIL_TAKE_ITEM, id, attachment) == MailResult::MAIL_NOT_FOUND);
    TF_CHECK_EQ(f.ew.inventory->count_item(f.player, kPotion), 2u);
    TF_CHECK_EQ(count_rows(f.ew.tw.characters_db(), "SELECT has_items FROM mail"), 0);
}

TF_TEST(s11_mail_needs_a_mailbox_and_valid_letters) {
    MailFixture f;
    const auto id = f.send_reward(10, {});
    f.mailbox.position.x = 3.5f;  // farther than 3 tiles
    TF_CHECK(f.request(Opcode::CMSG_MAIL_TAKE_MONEY, id) == MailResult::MAIL_TOO_FAR);
    TF_CHECK(!f.mail().send_system_mail({f.player.guid(), MailKind::system, "", "", 0, {}, 0}));  // no subject
    TF_CHECK(!f.mail().send_system_mail({f.player.guid(), MailKind::system, "x", "", s11::kMaxMoney + 1, {}, 0}));
}

TF_TEST(s11_mail_expired_letters_are_purged) {  // R32
    MailFixture f;
    f.send_reward(10, {{kPotion, 1}});
    f.ew.tw.characters_db().exec("UPDATE mail SET expire_at = 1");
    f.ew.tw.advance(std::chrono::seconds(61), std::chrono::seconds(1));
    TF_CHECK_EQ(count_rows(f.ew.tw.characters_db(), "SELECT COUNT(*) FROM mail"), 0);
    TF_CHECK_EQ(count_rows(f.ew.tw.characters_db(), "SELECT COUNT(*) FROM mail_items"), 0);
}
