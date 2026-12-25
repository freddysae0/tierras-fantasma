#include "game/systems/s09_items/use_item.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s06_spells.hpp"
#include "game/core/contracts/s09_items.hpp"
#include "game/core/contracts/s10_inventory.hpp"
#include "game/core/contracts/s11_trade.hpp"
#include "game/core/contracts/s17_zones.hpp"
#include "game/core/game_events.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <string>

namespace tf::s09 {

namespace {

constexpr std::size_t kRememberedRequests = 64;
constexpr std::uint32_t kHearthstoneEffect = 1;  // use_effect_id of the pilgrim's badge: 17 does it, and it is never spent

const char* result_name(UseItemResult result) {
    switch (result) {
        case UseItemResult::USE_ITEM_OK: return "ok";
        case UseItemResult::USE_ITEM_NOT_FOUND: return "not_found";
        case UseItemResult::USE_ITEM_NO_EFFECT: return "no_effect";
        case UseItemResult::USE_ITEM_REQUIREMENTS: return "requirements";
        case UseItemResult::USE_ITEM_CONFIRM_BIND: return "confirm_bind";
        case UseItemResult::USE_ITEM_LOCKED: return "locked";
        case UseItemResult::USE_ITEM_CAST_FAILED: return "cast_failed";
    }
    return "unknown";
}

void count_rejected(const char* reason) {
    metrics().increment(std::string("item_request_rejected_total{opcode=CMSG_USE_ITEM,reason=") + reason + "}");
}

}  // namespace

void UseItem::handle(Session& session, Packet& packet) {
    auto& p = packet.payload;
    const auto request_id = p.read_u32();
    const auto container = p.read_u8(), slot = p.read_u8();
    const auto item_guid = p.read_u64(), target = p.read_u64();
    const auto confirm = p.read_u8();
    Player* player = world_.player_of(session);
    if (!confirm || p.remaining() != 0 || !player) {
        count_rejected("malformed");
        return;
    }

    auto& state = sessions_[session.id()];
    const auto known = std::find_if(state.answers.begin(), state.answers.end(), [&](const Answer& a) { return a.request_id == *request_id; });
    if (known != state.answers.end()) {
        metrics().increment("item_use_repeated_total");
        send(session, *known);
        return;
    }
    const auto now = world_.now_ms();
    if (state.window_requests == 0 || now - state.window_start_ms >= 1000) {
        state.window_start_ms = now;
        state.window_requests = 0;
    }
    if (++state.window_requests > per_second_) {
        count_rejected("rate_limited");
        send(session, {*request_id, UseItemResult::USE_ITEM_CAST_FAILED, static_cast<std::uint8_t>(SpellFailReason::SPELL_FAILED_RATE_LIMITED)});
        return;
    }

    const Answer answer = use(*player, {*request_id, *container, *slot, *item_guid, ObjectGuid{*target}, *confirm != 0});
    if (answer.result != UseItemResult::USE_ITEM_OK) {
        count_rejected(result_name(answer.result));
        log::debug("item.request_rejected", {{"opcode", "CMSG_USE_ITEM"}, {"reason", result_name(answer.result)},
                                             {"character_guid", player->guid().counter()}});
    }
    state.answers.push_back(answer);
    if (state.answers.size() > kRememberedRequests) state.answers.pop_front();
    send(session, answer);
}

UseItem::Answer UseItem::use(Player& player, const Request& request) {
    Answer answer{request.request_id, UseItemResult::USE_ITEM_OK, 0};
    auto refuse = [&](UseItemResult result) {
        answer.result = result;
        return answer;
    };
    auto* inventory = world_.services().get<IInventory>();
    const ItemInstance* instance = items_.instance(player, request.item_guid);
    if (!inventory || !instance || inventory->stored_item_guid(player, request.container, request.slot) != request.item_guid)
        return refuse(UseItemResult::USE_ITEM_NOT_FOUND);
    const std::uint32_t entry = instance->entry, count = instance->count;
    const ItemInfo* info = items_.info(entry);
    if (!info || info->use_effect_id == 0) return refuse(UseItemResult::USE_ITEM_NO_EFFECT);
    if (!items_.can_use(player, entry)) return refuse(UseItemResult::USE_ITEM_REQUIREMENTS);
    if (const auto* trade = world_.services().get<ITrade>(); trade && inventory->count_item(player, entry) <= trade->locked_count(player, entry))
        return refuse(UseItemResult::USE_ITEM_LOCKED);
    const bool binds = info->bonding == static_cast<std::uint8_t>(ItemBonding::on_use) && !instance->bound;
    if (binds && !request.confirm_bind) return refuse(UseItemResult::USE_ITEM_CONFIRM_BIND);

    if (info->use_effect_id == kHearthstoneEffect) {
        if (auto* zones = world_.services().get<IZones>()) zones->use_hearthstone(player);  // it answers by itself
        return answer;
    }
    auto* spells = world_.services().get<ISpells>();
    if (!spells) return refuse(UseItemResult::USE_ITEM_NO_EFFECT);
    if (const auto failed = spells->try_cast(player, info->use_effect_id, request.target)) {
        answer.reason = static_cast<std::uint8_t>(*failed);
        return refuse(UseItemResult::USE_ITEM_CAST_FAILED);
    }

    // Everything happens in this tick: nothing can touch the item in between.
    if (binds) items_.bind(player, request.item_guid);
    if (info->charges > 0) {
        items_.use_charge(player, request.item_guid);
        const ItemInstance* left = items_.instance(player, request.item_guid);
        if (!left || left->count < count) inventory->take_one(player, request.item_guid);
        world_.events().publish(ItemUsed{player.guid(), entry});  // 24 saves the character now
    }
    metrics().increment("item_used_total");
    log::info("item.used", {{"entry", entry}, {"character_guid", player.guid().counter()}});
    return answer;
}

void UseItem::send(Session& session, const Answer& answer) {
    ByteBuffer b;
    b.write_u32(answer.request_id);
    b.write_u8(static_cast<std::uint8_t>(answer.result));
    b.write_u8(answer.reason);
    session.send({Opcode::SMSG_USE_ITEM_RESULT, std::move(b)});
}

}  // namespace tf::s09
