#include "game/systems/s11_economy/mail.hpp"

#include "common/db/database.hpp"
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/core/contracts/s24_persistence.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s11_economy/money.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <memory>
#include <string>
#include <vector>

namespace tf::s11 {

namespace {

std::int64_t guid_of(ObjectGuid player) { return static_cast<std::int64_t>(player.counter()); }

std::uint32_t count_unread(db::Database& db, std::int64_t receiver, std::int64_t now) {
    auto q = db.prepare("SELECT COUNT(*) FROM mail WHERE receiver_guid = ?1 AND read = 0 AND deliver_at <= ?2 AND expire_at > ?2");
    q.bind(1, receiver).bind(2, now);
    return q.step() ? static_cast<std::uint32_t>(q.column_int(0)) : 0;
}

}  // namespace

MailService::MailService(World& world, MoneyService& money, EconomySettings settings)
    : world_(world), money_(money), settings_(settings) {}

// ---------------------------------------------------------------- IMail ---

bool MailService::send_system_mail(const SystemMail& mail) {
    const bool valid = mail.receiver.type() == GuidType::player && !mail.subject.empty() &&
                       mail.subject.size() <= kMaxSubjectBytes && mail.body.size() <= kMaxSystemBodyBytes &&
                       mail.items.size() <= kMaxSystemAttachments && mail.money <= kMaxMoney &&
                       std::all_of(mail.items.begin(), mail.items.end(), [](const MailAttachment& a) { return a.item_entry != 0 && a.count != 0; });
    if (!valid) {
        log::warn("mail.rejected", {{"receiver_guid", mail.receiver.raw}, {"attachments", mail.items.size()}});
        return false;
    }
    struct Result {
        std::int64_t id = 0;
        std::uint32_t unread = 0;
    };
    auto result = std::make_shared<Result>();
    const std::int64_t expire_seconds = settings_.mail_expire_seconds;
    world_.characters_db().post(
        [mail, result, expire_seconds](db::Database& db) {
            const std::int64_t now = db::unix_now();
            db::Transaction tx(db);
            auto insert = db.prepare(
                "INSERT INTO mail (type, sender_guid, receiver_guid, subject, body, money, has_items, deliver_at, expire_at, correlation_id)"
                " VALUES (?1, 0, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9)");
            insert.bind(1, static_cast<int>(mail.kind))
                .bind(2, guid_of(mail.receiver))
                .bind(3, mail.subject)
                .bind(4, mail.body)
                .bind(5, static_cast<std::int64_t>(mail.money))
                .bind(6, mail.items.empty() ? 0 : 1)
                .bind(7, now)
                .bind(8, now + expire_seconds);
            if (mail.correlation_id) insert.bind(9, static_cast<std::int64_t>(mail.correlation_id));
            else insert.bind_null(9);
            insert.run();
            const std::int64_t id = db.last_insert_id();
            for (const auto& item : mail.items) {
                db.prepare("INSERT INTO mail_items (mail_id, item_entry, count) VALUES (?1, ?2, ?3)")
                    .bind(1, id)
                    .bind(2, item.item_entry)
                    .bind(3, item.count)
                    .run();
            }
            tx.commit();
            result->id = id;
            result->unread = count_unread(db, guid_of(mail.receiver), now);
        },
        [this, result, receiver = mail.receiver, kind = mail.kind, attachments = mail.items.size(), money = mail.money] {
            if (result->id == 0) return;
            metrics().increment("mail_sent_total.system");
            log::info("mail.sent", {{"mail_id", result->id},
                                    {"type", static_cast<int>(kind)},
                                    {"receiver_guid", receiver.raw},
                                    {"attachments", attachments},
                                    {"money", money}});
            if (Player* player = world_.find_player(receiver)) {
                ByteBuffer b;
                b.write_u32(result->unread);
                world_.send_to(*player, {Opcode::SMSG_NEW_MAIL, std::move(b)});
            }
        });
    return true;
}

// ------------------------------------------------------------- wiring ---

void MailService::register_handlers() {
    auto with_player = [this](auto fn) {
        return [this, fn](Session& session, Packet& packet) {
            if (Player* player = world_.player_of(session)) fn(*player, packet.payload);
        };
    };
    auto& ops = world_.opcodes();
    ops.add(Opcode::CMSG_GET_MAIL_LIST, SessionState::in_world, with_player([this](Player& p, ByteBuffer& b) {
        if (auto mailbox = b.read_u64()) handle_list(p, *mailbox);
    }));
    ops.add(Opcode::CMSG_MAIL_TAKE_ITEM, SessionState::in_world, with_player([this](Player& p, ByteBuffer& b) {
        auto request = b.read_u32();
        auto mailbox = b.read_u64();
        auto mail = b.read_u64();
        auto attachment = b.read_u64();
        if (request && mailbox && mail && attachment) handle_take_item(p, *request, *mailbox, *mail, *attachment);
    }));
    ops.add(Opcode::CMSG_MAIL_TAKE_MONEY, SessionState::in_world, with_player([this](Player& p, ByteBuffer& b) {
        auto request = b.read_u32();
        auto mailbox = b.read_u64();
        auto mail = b.read_u64();
        if (request && mailbox && mail) handle_take_money(p, *request, *mailbox, *mail);
    }));
    ops.add(Opcode::CMSG_MAIL_DELETE, SessionState::in_world, with_player([this](Player& p, ByteBuffer& b) {
        auto request = b.read_u32();
        auto mailbox = b.read_u64();
        auto mail = b.read_u64();
        if (request && mailbox && mail) handle_delete(p, *request, *mailbox, *mail);
    }));
}

void MailService::subscribe_events() {
    world_.events().subscribe<PlayerEnteredWorld>([this](const PlayerEnteredWorld& e) { notify_unread(e.player); });
}

void MailService::update(std::uint64_t elapsed_ms) {
    since_purge_ms_ += elapsed_ms;
    if (since_purge_ms_ < 60'000) return;
    since_purge_ms_ = 0;
    // R32: system letters have no sender to go back to, so an expired one is deleted with its attachments.
    world_.characters_db().post([](db::Database& db) {
        const std::int64_t now = db::unix_now();
        db::Transaction tx(db);
        db.prepare("DELETE FROM mail_items WHERE mail_id IN (SELECT id FROM mail WHERE expire_at <= ?1)").bind(1, now).run();
        db.prepare("DELETE FROM mail WHERE expire_at <= ?1").bind(1, now).run();
        const int deleted = db.changes();
        tx.commit();
        if (deleted > 0) {
            metrics().increment("mail_expired_total", static_cast<std::uint64_t>(deleted));
            log::info("mail.expired", {{"count", deleted}});
        }
    });
}

// ----------------------------------------------------------- handlers ---

bool MailService::near_mailbox(const Player& player, std::uint64_t mailbox_guid) {
    return usable_npc(world_, player, mailbox_guid, NpcFlag::mailbox, settings_.mailbox_range, false) != nullptr;
}

void MailService::handle_list(Player& player, std::uint64_t mailbox_guid) {
    if (!near_mailbox(player, mailbox_guid)) return;
    struct Mail {
        std::int64_t id, type, sender, money, expire_at, read;
        std::string subject, body;
    };
    struct Attachment {
        std::int64_t mail_id, id, entry, count;
    };
    struct Result {
        std::int64_t now = 0;
        std::vector<Mail> mails;
        std::vector<Attachment> attachments;
    };
    auto result = std::make_shared<Result>();
    const std::int64_t receiver = guid_of(player.guid());
    world_.characters_db().post(
        [result, receiver](db::Database& db) {
            result->now = db::unix_now();
            auto q = db.prepare(
                "SELECT id, type, sender_guid, subject, body, money, expire_at, read FROM mail"
                " WHERE receiver_guid = ?1 AND deliver_at <= ?2 AND expire_at > ?2 ORDER BY id LIMIT ?3");
            q.bind(1, receiver).bind(2, result->now).bind(3, kMailListLimit);
            while (q.step()) {
                result->mails.push_back({q.column_int(0), q.column_int(1), q.column_int(2), q.column_int(5), q.column_int(6),
                                         q.column_int(7), q.column_text(3), q.column_text(4)});
            }
            for (const auto& mail : result->mails) {
                auto a = db.prepare("SELECT id, item_entry, count FROM mail_items WHERE mail_id = ?1 ORDER BY id");
                a.bind(1, mail.id);
                while (a.step()) result->attachments.push_back({mail.id, a.column_int(0), a.column_int(1), a.column_int(2)});
            }
            db.prepare("UPDATE mail SET read = 1 WHERE receiver_guid = ?1 AND deliver_at <= ?2").bind(1, receiver).bind(2, result->now).run();
        },
        [this, result, guid = player.guid()] {
            Player* target = world_.find_player(guid);
            if (!target) return;
            ByteBuffer b;
            b.write_u8(static_cast<std::uint8_t>(result->mails.size()));
            for (const auto& mail : result->mails) {
                b.write_u64(static_cast<std::uint64_t>(mail.id));
                b.write_u8(static_cast<std::uint8_t>(mail.type));
                b.write_u64(mail.sender == 0 ? 0 : ObjectGuid::make(GuidType::player, static_cast<std::uint64_t>(mail.sender)).raw);
                b.write_string(mail.subject);
                b.write_string(mail.body);
                b.write_u64(static_cast<std::uint64_t>(mail.money));
                b.write_u32(static_cast<std::uint32_t>(std::max<std::int64_t>(0, mail.expire_at - result->now)));
                b.write_u8(mail.read ? 1 : 0);
            }
            const std::size_t shown = std::min<std::size_t>(result->attachments.size(), 255);
            b.write_u8(static_cast<std::uint8_t>(shown));
            for (std::size_t i = 0; i < shown; ++i) {
                const auto& a = result->attachments[i];
                b.write_u64(static_cast<std::uint64_t>(a.mail_id));
                b.write_u64(static_cast<std::uint64_t>(a.id));
                b.write_u32(static_cast<std::uint32_t>(a.entry));
                b.write_u32(static_cast<std::uint32_t>(a.count));
            }
            world_.send_to(*target, {Opcode::SMSG_MAIL_LIST, std::move(b)});
        });
}

void MailService::handle_take_money(Player& player, std::uint32_t request_id, std::uint64_t mailbox_guid, std::uint64_t mail_id) {
    if (!near_mailbox(player, mailbox_guid)) return send_result(player.guid(), request_id, MailAction::MAIL_ACTION_TAKE_MONEY, MailResult::MAIL_TOO_FAR, mail_id);
    struct Result {
        MailResult result = MailResult::MAIL_NOT_FOUND;
        std::int64_t taken = 0;
    };
    auto result = std::make_shared<Result>();
    const std::int64_t receiver = guid_of(player.guid());
    const auto room = static_cast<std::int64_t>(kMaxMoney - money_.money(player));
    const auto id = static_cast<std::int64_t>(mail_id);
    world_.characters_db().post(
        [result, receiver, room, id](db::Database& db) {
            auto q = db.prepare("SELECT money FROM mail WHERE id = ?1 AND receiver_guid = ?2 AND deliver_at <= ?3");
            q.bind(1, id).bind(2, receiver).bind(3, db::unix_now());
            const std::int64_t money = q.step() ? q.column_int(0) : 0;
            if (money == 0) return;  // MAIL_NOT_FOUND: no letter or already taken
            if (money > room) {
                result->result = MailResult::MAIL_MONEY_CAP;  // R4
                return;
            }
            // R31: the guard `money = X` makes a second request change nothing.
            db.prepare("UPDATE mail SET money = 0 WHERE id = ?1 AND money = ?2").bind(1, id).bind(2, money).run();
            if (db.changes() != 1) return;
            result->taken = money;
            result->result = MailResult::MAIL_OK;
        },
        [this, result, guid = player.guid(), request_id, mail_id, id] {
            Player* target = world_.find_player(guid);
            if (result->taken > 0 && (!target || !money_.modify_money(*target, result->taken, MoneyReason::mail, mail_id))) {
                // The money no longer fits (or the player left): it goes back to the letter.
                world_.characters_db().post([id, taken = result->taken](db::Database& db) {
                    db.prepare("UPDATE mail SET money = money + ?1 WHERE id = ?2").bind(1, taken).bind(2, id).run();
                });
                result->result = MailResult::MAIL_MONEY_CAP;
                result->taken = 0;
            }
            send_result(guid, request_id, MailAction::MAIL_ACTION_TAKE_MONEY, result->result, mail_id);
            if (result->taken > 0) request_save(guid);
        });
}

void MailService::handle_take_item(Player& player, std::uint32_t request_id, std::uint64_t mailbox_guid, std::uint64_t mail_id,
                                   std::uint64_t attachment_id) {
    if (!near_mailbox(player, mailbox_guid)) return send_result(player.guid(), request_id, MailAction::MAIL_ACTION_TAKE_ITEM, MailResult::MAIL_TOO_FAR, mail_id);
    struct Found {
        std::uint32_t entry = 0, count = 0;
        bool deleted = false;
    };
    auto found = std::make_shared<Found>();
    const std::int64_t receiver = guid_of(player.guid());
    const auto mail = static_cast<std::int64_t>(mail_id);
    const auto attachment = static_cast<std::int64_t>(attachment_id);

    // Phase 1: what is it? Phase 2 (only if it fits): take it with a guarded DELETE (R30).
    world_.characters_db().post(
        [found, receiver, mail, attachment](db::Database& db) {
            auto q = db.prepare(
                "SELECT mi.item_entry, mi.count FROM mail_items mi JOIN mail m ON m.id = mi.mail_id"
                " WHERE mi.id = ?1 AND m.id = ?2 AND m.receiver_guid = ?3 AND m.deliver_at <= ?4");
            q.bind(1, attachment).bind(2, mail).bind(3, receiver).bind(4, db::unix_now());
            if (!q.step()) return;
            found->entry = static_cast<std::uint32_t>(q.column_int(0));
            found->count = static_cast<std::uint32_t>(q.column_int(1));
        },
        [this, found, guid = player.guid(), request_id, mail_id, mail, attachment] {
            Player* target = world_.find_player(guid);
            auto* inventory = world_.services().get<IInventory>();
            if (!target || found->entry == 0) return send_result(guid, request_id, MailAction::MAIL_ACTION_TAKE_ITEM, MailResult::MAIL_NOT_FOUND, mail_id);
            if (!inventory || !inventory->can_store(*target, found->entry, found->count)) {
                return send_result(guid, request_id, MailAction::MAIL_ACTION_TAKE_ITEM, MailResult::MAIL_INV_FULL, mail_id);
            }
            world_.characters_db().post(
                [found, mail, attachment](db::Database& db) {
                    db::Transaction tx(db);
                    db.prepare("DELETE FROM mail_items WHERE id = ?1 AND mail_id = ?2").bind(1, attachment).bind(2, mail).run();
                    found->deleted = db.changes() == 1;
                    db.prepare("UPDATE mail SET has_items = EXISTS (SELECT 1 FROM mail_items WHERE mail_id = ?1) WHERE id = ?1").bind(1, mail).run();
                    tx.commit();
                },
                [this, found, guid, request_id, mail_id, mail] {
                    Player* owner = world_.find_player(guid);
                    auto* inv = world_.services().get<IInventory>();
                    if (!found->deleted) return send_result(guid, request_id, MailAction::MAIL_ACTION_TAKE_ITEM, MailResult::MAIL_NOT_FOUND, mail_id);
                    if (!owner || !inv || !inv->add_item(*owner, found->entry, found->count).ok) {
                        // It stopped fitting meanwhile: back to the letter.
                        world_.characters_db().post([found, mail](db::Database& db) {
                            db.prepare("INSERT INTO mail_items (mail_id, item_entry, count) VALUES (?1, ?2, ?3)")
                                .bind(1, mail).bind(2, found->entry).bind(3, found->count).run();
                            db.prepare("UPDATE mail SET has_items = 1 WHERE id = ?1").bind(1, mail).run();
                        });
                        return send_result(guid, request_id, MailAction::MAIL_ACTION_TAKE_ITEM, MailResult::MAIL_INV_FULL, mail_id);
                    }
                    send_result(guid, request_id, MailAction::MAIL_ACTION_TAKE_ITEM, MailResult::MAIL_OK, mail_id);
                    request_save(guid);
                });
        });
}

void MailService::handle_delete(Player& player, std::uint32_t request_id, std::uint64_t mailbox_guid, std::uint64_t mail_id) {
    if (!near_mailbox(player, mailbox_guid)) return send_result(player.guid(), request_id, MailAction::MAIL_ACTION_DELETE, MailResult::MAIL_TOO_FAR, mail_id);
    auto result = std::make_shared<MailResult>(MailResult::MAIL_NOT_FOUND);
    const std::int64_t receiver = guid_of(player.guid());
    const auto id = static_cast<std::int64_t>(mail_id);
    world_.characters_db().post(
        [result, receiver, id](db::Database& db) {
            db.prepare(
                  "DELETE FROM mail WHERE id = ?1 AND receiver_guid = ?2 AND money = 0"
                  " AND NOT EXISTS (SELECT 1 FROM mail_items WHERE mail_id = ?1)")
                .bind(1, id)
                .bind(2, receiver)
                .run();
            if (db.changes() == 1) {
                *result = MailResult::MAIL_OK;
                return;
            }
            auto q = db.prepare("SELECT 1 FROM mail WHERE id = ?1 AND receiver_guid = ?2");
            q.bind(1, id).bind(2, receiver);
            if (q.step()) *result = MailResult::MAIL_NOT_EMPTY;
        },
        [this, result, guid = player.guid(), request_id, mail_id] { send_result(guid, request_id, MailAction::MAIL_ACTION_DELETE, *result, mail_id); });
}

// -------------------------------------------------------------- utils ---

void MailService::send_result(ObjectGuid player, std::uint32_t request_id, MailAction action, MailResult result, std::uint64_t mail_id) {
    Player* target = world_.find_player(player);
    if (!target) return;
    ByteBuffer b;
    b.write_u32(request_id);
    b.write_u8(static_cast<std::uint8_t>(action));
    b.write_u8(static_cast<std::uint8_t>(result));
    b.write_u64(mail_id);
    world_.send_to(*target, {Opcode::SMSG_MAIL_RESULT, std::move(b)});
}

void MailService::notify_unread(ObjectGuid player) {
    auto unread = std::make_shared<std::uint32_t>(0);
    world_.characters_db().post([unread, receiver = guid_of(player)](db::Database& db) { *unread = count_unread(db, receiver, db::unix_now()); },
                                [this, unread, player] {
                                    Player* target = world_.find_player(player);
                                    if (!target || *unread == 0) return;
                                    ByteBuffer b;
                                    b.write_u32(*unread);
                                    world_.send_to(*target, {Opcode::SMSG_NEW_MAIL, std::move(b)});
                                });
}

void MailService::request_save(ObjectGuid player) {
    auto* persistence = world_.services().get<IPersistence>();
    if (Player* target = world_.find_player(player); target && persistence) persistence->request_save(*target);
}

}  // namespace tf::s11
