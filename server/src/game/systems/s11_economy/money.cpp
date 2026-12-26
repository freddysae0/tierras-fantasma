#include "game/systems/s11_economy/money.hpp"

#include "common/db/database.hpp"
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s11_economy/economy.hpp"
#include "game/world.hpp"

#include <string>

namespace tf::s11 {

static_assert(static_cast<int>(MoneyReason::vendor_buyback) == static_cast<int>(MoneyReasonCode::MONEY_VENDOR_BUYBACK),
              "MoneyReason and the MoneyReasonCode enum of 11-economy.json must keep the same order");

std::string_view reason_name(MoneyReason reason) {
    switch (reason) {
        case MoneyReason::loot: return "LOOT_MONEY";
        case MoneyReason::vendor_buy: return "VENDOR_BUY";
        case MoneyReason::vendor_sell: return "VENDOR_SELL";
        case MoneyReason::repair: return "REPAIR";
        case MoneyReason::trade: return "TRADE";
        case MoneyReason::mail: return "MAIL_MONEY";
        case MoneyReason::auction: return "AUCTION";
        case MoneyReason::quest: return "QUEST_REWARD";
        case MoneyReason::training: return "TRAINING";
        case MoneyReason::breach: return "BATTLE_REWARD";
        case MoneyReason::gm: return "GM";
        case MoneyReason::other: return "OTHER";
        case MoneyReason::vendor_buyback: return "VENDOR_BUYBACK";
    }
    return "OTHER";
}

std::uint64_t MoneyService::money(const Player& player) const {
    const auto* state = player.get<MoneyState>();
    return state ? state->money : 0;
}

std::uint64_t MoneyService::available(const Player& player) const {
    const auto* state = player.get<MoneyState>();
    return state ? state->money - state->reserved : 0;
}

bool MoneyService::can_receive(const Player& player, std::uint64_t amount) const {
    return amount <= kMaxMoney && money(player) <= kMaxMoney - amount;
}

bool MoneyService::modify_money(Player& player, std::int64_t delta, MoneyReason reason) {
    return modify_money(player, delta, reason, 0);
}

bool MoneyService::modify_money(Player& player, std::int64_t delta, MoneyReason reason, std::uint64_t correlation_id) {
    auto& state = player.get_or_add<MoneyState>();
    const std::uint64_t magnitude = delta < 0 ? 0 - static_cast<std::uint64_t>(delta) : static_cast<std::uint64_t>(delta);
    if (delta < 0 && magnitude > state.money - state.reserved) return false;  // R3 (reserved money is not spendable)
    if (delta > 0 && !can_receive(player, magnitude)) {                         // R4
        metrics().increment("money_cap_rejected_total");
        return false;
    }
    if (delta == 0) return true;
    state.money = delta < 0 ? state.money - magnitude : state.money + magnitude;
    state.pending_ledger.push_back({db::unix_now(), delta, state.money, reason, correlation_id});

    const std::string name(reason_name(reason));
    if (reason == MoneyReason::trade) {
        if (delta > 0) metrics().increment("money_transferred_total.trade", magnitude);
    } else {
        metrics().increment((delta > 0 ? "money_created_total." : "money_destroyed_total.") + name, magnitude);
    }
    log::debug("money.changed", {{"character_guid", player.guid().raw},
                                 {"delta", delta},
                                 {"balance_after", state.money},
                                 {"reason", name},
                                 {"correlation_id", correlation_id}});

    send_money(player, delta, reason);
    world_.events().publish(MoneyChanged{player.guid(), delta, state.money});
    return true;
}

void MoneyService::send_money(const Player& player, std::int64_t delta, MoneyReason reason) {
    ByteBuffer b;
    b.write_u64(money(player));
    b.write_u64(delta < 0 ? 0 - static_cast<std::uint64_t>(delta) : static_cast<std::uint64_t>(delta));
    b.write_u8(delta < 0 ? 1 : 0);
    b.write_u8(static_cast<std::uint8_t>(reason));
    world_.send_to(player, {Opcode::SMSG_MONEY_UPDATE, std::move(b)});
}

bool MoneyService::reserve(Player& player, std::uint64_t amount) {
    auto& state = player.get_or_add<MoneyState>();
    if (amount > state.money - state.reserved) return false;
    state.reserved += amount;
    return true;
}

void MoneyService::release(Player& player, std::uint64_t amount) {
    auto& state = player.get_or_add<MoneyState>();
    state.reserved = amount > state.reserved ? 0 : state.reserved - amount;
}

CharacterPart MoneyService::character_part() const {
    CharacterPart part;
    part.name = "s11_economy";
    part.load = [](db::Database& db, ObjectGuid guid) -> CharacterPart::Apply {
        auto q = db.prepare("SELECT money FROM character_money WHERE character_guid = ?1");
        q.bind(1, static_cast<std::int64_t>(guid.counter()));
        const std::uint64_t money = q.step() ? static_cast<std::uint64_t>(q.column_int(0)) : 0;
        return [money](Player& player) {
            auto& state = player.get_or_add<MoneyState>();
            state.money = money;
            state.reserved = 0;
        };
    };
    part.snapshot = [](const Player& player) -> CharacterPart::Write {
        const auto* state = player.get<MoneyState>();
        if (!state) return {};  // never loaded nor changed: nothing to write
        const auto guid = static_cast<std::int64_t>(player.guid().counter());
        const auto money = static_cast<std::int64_t>(state->money);
        auto ledger = std::move(state->pending_ledger);
        state->pending_ledger.clear();
        return [guid, money, ledger = std::move(ledger)](db::Database& db) {
            db.prepare(
                  "INSERT INTO character_money (character_guid, money) VALUES (?1, ?2)"
                  " ON CONFLICT(character_guid) DO UPDATE SET money = excluded.money")
                .bind(1, guid)
                .bind(2, money)
                .run();
            for (const auto& row : ledger) {
                auto insert = db.prepare(
                    "INSERT INTO money_ledger (at, character_guid, delta, balance_after, reason, correlation_id)"
                    " VALUES (?1, ?2, ?3, ?4, ?5, ?6)");
                insert.bind(1, row.at)
                    .bind(2, guid)
                    .bind(3, row.delta)
                    .bind(4, static_cast<std::int64_t>(row.balance_after))
                    .bind(5, reason_name(row.reason));
                if (row.correlation_id) insert.bind(6, static_cast<std::int64_t>(row.correlation_id));
                else insert.bind_null(6);
                insert.run();
            }
        };
    };
    part.erase = [](db::Database& db, ObjectGuid guid) {
        db.prepare("DELETE FROM character_money WHERE character_guid = ?1").bind(1, static_cast<std::int64_t>(guid.counter())).run();
    };
    return part;
}

}  // namespace tf::s11
