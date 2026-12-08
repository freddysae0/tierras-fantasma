// System mail (R26, R30, R31): letters with items and money from the game
// itself (breach rewards, loot that did not fit), free of postage and
// delivered at once. Player mail is v0.2.
//
// The database is the source of truth: every action is a job on the
// characters DB worker with a guard in its UPDATE/DELETE, so a letter's money
// or attachment can be taken only once even if the client sends the request
// twice (case 21). The world thread changes the inventory and the money in
// the job's callback.
#pragma once

#include "game/core/contracts/s11_mail.hpp"
#include "game/core/entity.hpp"
#include "game/systems/s11_economy/economy.hpp"

#include <cstdint>

namespace tf {
class World;
}

namespace tf::s11 {

class MoneyService;

constexpr std::size_t kMaxSubjectBytes = 64;
constexpr std::size_t kMaxSystemBodyBytes = 200;
constexpr std::size_t kMaxSystemAttachments = 12;
constexpr int kMailListLimit = 50;

class MailService final : public IMail {
public:
    MailService(World& world, MoneyService& money, EconomySettings settings);

    bool send_system_mail(const SystemMail& mail) override;

    void register_handlers();
    void subscribe_events();
    void update(std::uint64_t elapsed_ms);  // purges expired letters once a minute (R32)

private:
    void handle_list(Player& player, std::uint64_t mailbox_guid);
    void handle_take_item(Player& player, std::uint32_t request_id, std::uint64_t mailbox_guid, std::uint64_t mail_id,
                          std::uint64_t attachment_id);
    void handle_take_money(Player& player, std::uint32_t request_id, std::uint64_t mailbox_guid, std::uint64_t mail_id);
    void handle_delete(Player& player, std::uint32_t request_id, std::uint64_t mailbox_guid, std::uint64_t mail_id);

    bool near_mailbox(const Player& player, std::uint64_t mailbox_guid);
    void send_result(ObjectGuid player, std::uint32_t request_id, MailAction action, MailResult result, std::uint64_t mail_id);
    void notify_unread(ObjectGuid player);
    void request_save(ObjectGuid player);

    World& world_;
    MoneyService& money_;
    EconomySettings settings_;
    std::uint64_t since_purge_ms_ = 0;
};

}  // namespace tf::s11
