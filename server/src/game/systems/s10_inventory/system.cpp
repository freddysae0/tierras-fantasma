// System 10 · Inventory and equipment (docs/sistemas/10-inventario-y-equipo.md).
//
// install() loads the rules, provides IInventory, registers the opcodes and the
// CharacterPart of character_inventory, and listens to PlayerEnteredWorld to
// hand out the starting items and send SMSG_INVENTORY_FULL.
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/contracts/s03_stats.hpp"
#include "game/core/game_events.hpp"
#include "game/core/system.hpp"
#include "game/systems/s10_inventory/inventory.hpp"
#include "game/systems/s10_inventory/persistence.hpp"
#include "game/world.hpp"

#include <memory>
#include <string>

namespace tf::s10 {

namespace {

constexpr std::size_t kRememberedReplies = 16;

struct SlotRef {
    SlotKey key;
    std::uint64_t guid = 0;
};

std::optional<SlotRef> read_slot(ByteBuffer& b) {
    auto container = b.read_u8();
    auto slot = b.read_u8();
    auto guid = b.read_u64();
    if (!container || !slot || !guid) return std::nullopt;
    return SlotRef{{*container, *slot}, *guid};
}

class InventorySystem final : public System {
public:
    std::string_view name() const override { return "s10_inventory"; }

    bool install(World& world) override {
        auto json = world.content().load("s10_inventory/inventory.json");
        if (!json) {
            log::error("inventory.rules_missing", {});
            return false;
        }
        std::string error;
        auto rules = parse_rules(*json, error);
        if (!rules) {
            log::error("inventory.rules_invalid", {{"error", error}});
            return false;
        }
        inventory_ = std::make_shared<Inventory>(world, std::move(*rules));
        max_requests_per_second_ = static_cast<std::uint32_t>(world.config().get_int("Inventory.MaxRequestsPerSecond", 20));
        world.services().provide<IInventory>(inventory_);
        world.characters().add_part(make_character_part());

        add_handler(world, Opcode::CMSG_SWAP_ITEM, [this](Player& player, std::uint32_t id, ByteBuffer& b) -> std::optional<OpResult> {
            auto src = read_slot(b);
            auto dst = read_slot(b);
            if (!src || !dst) return std::nullopt;
            return inventory_->swap(player, id, src->key, src->guid, dst->key, dst->guid);
        });
        add_handler(world, Opcode::CMSG_SPLIT_ITEM, [this](Player& player, std::uint32_t id, ByteBuffer& b) -> std::optional<OpResult> {
            auto src = read_slot(b);
            auto dst_container = b.read_u8();
            auto dst_slot = b.read_u8();
            auto count = b.read_u32();
            if (!src || !dst_container || !dst_slot || !count) return std::nullopt;
            return inventory_->split(player, id, src->key, src->guid, {*dst_container, *dst_slot}, *count);
        });
        add_handler(world, Opcode::CMSG_EQUIP_ITEM, [this](Player& player, std::uint32_t id, ByteBuffer& b) -> std::optional<OpResult> {
            auto src = read_slot(b);
            if (!src) return std::nullopt;
            return inventory_->equip(player, id, src->key, src->guid);
        });
        add_handler(world, Opcode::CMSG_AUTOSTORE_ITEM, [this](Player& player, std::uint32_t id, ByteBuffer& b) -> std::optional<OpResult> {
            auto src = read_slot(b);
            if (!src) return std::nullopt;
            return inventory_->autostore(player, id, src->key, src->guid);
        });
        add_handler(world, Opcode::CMSG_DESTROY_ITEM, [this](Player& player, std::uint32_t id, ByteBuffer& b) -> std::optional<OpResult> {
            auto at = read_slot(b);
            auto count = b.read_u32();
            auto confirm = b.read_u8();
            if (!at || !count || !confirm) return std::nullopt;
            return inventory_->destroy(player, id, at->key, at->guid, *count, *confirm != 0);
        });

        world.events().subscribe<PlayerEnteredWorld>([this, &world](const PlayerEnteredWorld& e) {
            Player* player = world.find_player(e.player);
            if (!player) return;
            player->get_or_add<InventoryState>().recent_replies.clear();  // the new client counts from 1
            if (e.first_login) give_starting_items(*player);
            world.send_to(*player, inventory_->full_packet(*player));
            // Stats may depend on the loaded gear.
            if (auto* stats = world.services().get<IUnitStats>()) stats->recalculate(*player);
        });
        return true;
    }

private:
    using Handler = std::function<std::optional<OpResult>(Player&, std::uint32_t request_id, ByteBuffer&)>;

    // Common path of every inventory request: flood limit, repeated
    // request_id, parse, run, reply (R20, R23, R25).
    void add_handler(World& world, Opcode opcode, Handler handler) {
        world.opcodes().add(opcode, SessionState::in_world, [this, &world, opcode, handler](Session& session, Packet& packet) {
            Player* player = world.player_of(session);
            if (!player) return;
            auto& state = player->get_or_add<InventoryState>();
            if (world.now_ms() >= state.window_start_ms + 1000) {
                state.window_start_ms = world.now_ms();
                state.window_requests = 0;
            }
            if (++state.window_requests > max_requests_per_second_) {
                metrics().increment("inventory_flood_dropped_total");
                return;
            }
            auto request_id = packet.payload.read_u32();
            if (!request_id) return;
            for (const auto& [id, reply] : state.recent_replies) {
                if (*request_id != 0 && id == *request_id) {
                    session.send(reply);  // already applied: same answer, no second effect
                    return;
                }
            }

            auto result = handler(*player, *request_id, packet.payload);
            if (!result) {
                metrics().increment("inventory_requests_total." + std::string(opcode_name(opcode)) + ".malformed");
                return;
            }
            Packet reply = result->ok() ? std::move(result->update) : error_packet(*request_id, *result->error);
            metrics().increment("inventory_requests_total." + std::string(opcode_name(opcode)) +
                                (result->ok() ? ".ok" : ".error"));
            if (!result->ok()) {
                log::info("inventory.move", {{"character_guid", player->guid().raw},
                                             {"opcode", opcode_name(opcode)},
                                             {"result", static_cast<int>(*result->error)}});
            }
            if (*request_id != 0) {
                state.recent_replies.emplace_back(*request_id, reply);
                if (state.recent_replies.size() > kRememberedReplies) state.recent_replies.pop_front();
            }
            session.send(std::move(reply));
        });
    }

    void give_starting_items(Player& player) {
        auto it = inventory_->rules().starting_items.find(player.class_id);
        if (it == inventory_->rules().starting_items.end()) return;
        for (const StartingItem& item : it->second) {
            const AddItemResult added = inventory_->add_item_quiet(player, item.item_id, item.count, true);
            if (added.added == 0) {
                log::warn("inventory.starting_item_missing", {{"item_id", item.item_id}, {"class_id", player.class_id}});
                continue;
            }
            if (!item.equip) continue;
            if (auto at = inventory_->find_in_storage(player, item.item_id)) {
                const auto* state = player.get<InventoryState>();
                const std::uint64_t guid = state->slots.at(*at).guid;
                inventory_->equip(player, 0, *at, guid);  // if it cannot be worn, it stays in the backpack
            }
        }
    }

    std::shared_ptr<Inventory> inventory_;
    std::uint32_t max_requests_per_second_ = 20;
};

}  // namespace

}  // namespace tf::s10

namespace tf::systems {
std::unique_ptr<System> make_s10_inventory() { return std::make_unique<s10::InventorySystem>(); }
}  // namespace tf::systems
