// Contract of system 11: system mail (docs/sistemas/11-moneda-vendedores-y-comercio.md, R26).
// Breach rewards (18), loot that did not fit (12) and, later, the auction
// house send letters with items and money, free of postage. The receiver may
// be offline: the letter is written to the database and shown at a mailbox.
// Adding a method is fine (with a default body, so fakes keep compiling).
#pragma once

#include "game/core/entity.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace tf {

enum class MailKind : std::uint8_t { player = 0, system = 1, auction = 2, battle = 3 };  // = MailType on the wire

struct MailAttachment {
    std::uint32_t item_entry = 0;
    std::uint32_t count = 0;
};

struct SystemMail {
    ObjectGuid receiver;               // a player guid (online or not)
    MailKind kind = MailKind::system;
    std::string subject;               // text key for the client, 1-64 bytes (e.g. "mail.breach_reward")
    std::string body;                  // text key or short text, up to 200 bytes
    std::uint64_t money = 0;           // cornados
    std::vector<MailAttachment> items; // up to 12
    std::uint64_t correlation_id = 0;  // e.g. the battle id
};

class IMail {
public:
    virtual ~IMail() = default;
    // Queues the letter (written on the DB worker). False if it is invalid
    // (no receiver, subject or body too long, too many attachments, money above the cap).
    virtual bool send_system_mail(const SystemMail& mail) = 0;
};

}  // namespace tf
