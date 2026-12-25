// System 12 · Botín (docs/sistemas/12-botin.md).
//
// install(): loads every table of server/data/s12_loot/ (and refuses to start
// if a group adds up to more than 100 % or a reference is unknown or
// circular), provides ILoot, listens to CreatureKilled, registers the opcodes
// of shared/protocol/opcodes/12-loot.json and the CharacterPart of the
// pending box (table character_loot_pending).
#include "common/log.hpp"
#include "game/core/game_events.hpp"
#include "game/core/system.hpp"
#include "game/systems/s12_loot/loot_service.hpp"
#include "game/world.hpp"

#include <memory>

namespace tf::systems {

namespace {

using loot::LootService;

class LootSystem final : public System {
public:
    std::string_view name() const override { return "s12_loot"; }

    bool install(World& world) override {
        auto& content = world.content();
        loot::LootTables tables;
        for (const auto& file : content.list("s12_loot")) {
            auto json = content.load(file);
            if (!json) return false;  // the content store already has the error
            if (auto error = tables.add_file(*json, file); !error.empty()) {
                content.add_error(error);
                return false;
            }
        }
        if (auto error = tables.finish(); !error.empty()) {
            content.add_error("s12_loot: " + error);
            return false;
        }
        const auto table_count = tables.size();

        service_ = std::make_shared<LootService>(world, loot::config_from(world.config()), std::move(tables));
        world.services().provide<ILoot>(service_);
        world.characters().add_part(service_->character_part());

        auto svc = service_;
        world.events().subscribe<CreatureKilled>([svc](const CreatureKilled& e) { svc->on_creature_killed(e); });
        world.events().subscribe<PlayerEnteredWorld>([&world, svc](const PlayerEnteredWorld& e) {
            if (Player* player = world.find_player(e.player)) svc->on_entered_world(*player);
        });
        world.events().subscribe<GroupChanged>([svc](const GroupChanged& e) { svc->on_group_changed(e.group_id); });
        register_opcodes(world);
        log::info("loot.installed", {{"tables", table_count}});
        return true;
    }

    void update(World& /*world*/, std::chrono::milliseconds /*elapsed*/) override { service_->update(); }

private:
    // Every handler: the session's player, or nothing (in_world already checked by the table).
    template <class Fn>
    void on(World& world, Opcode opcode, Fn fn) {
        world.opcodes().add(opcode, SessionState::in_world, [&world, fn](Session& session, Packet& packet) {
            if (Player* player = world.player_of(session)) fn(*player, packet.payload);
        });
    }

    void register_opcodes(World& world) {
        auto svc = service_;
        on(world, Opcode::CMSG_LOOT, [svc](Player& player, ByteBuffer& in) {
            if (auto target = in.read_u64()) svc->handle_loot(player, ObjectGuid{*target});
        });
        on(world, Opcode::CMSG_AUTOSTORE_LOOT_ITEM, [svc](Player& player, ByteBuffer& in) {
            const auto request = in.read_u32();
            const auto loot_id = in.read_u32();
            const auto slot = in.read_u8();
            if (request && loot_id && slot) svc->handle_take_item(player, *request, *loot_id, *slot);
        });
        on(world, Opcode::CMSG_LOOT_MONEY, [svc](Player& player, ByteBuffer& in) {
            const auto request = in.read_u32();
            const auto loot_id = in.read_u32();
            if (request && loot_id) svc->handle_take_money(player, *request, *loot_id);
        });
        on(world, Opcode::CMSG_AUTOLOOT_ALL, [svc](Player& player, ByteBuffer& in) {
            if (auto loot_id = in.read_u32()) svc->handle_take_all(player, *loot_id);
        });
        on(world, Opcode::CMSG_LOOT_RELEASE, [svc](Player& player, ByteBuffer& in) {
            if (auto loot_id = in.read_u32()) svc->handle_release(player, *loot_id);
        });
        on(world, Opcode::CMSG_LOOT_ROLL, [svc](Player& player, ByteBuffer& in) {
            const auto roll_id = in.read_u32();
            const auto choice = in.read_u8();
            if (roll_id && choice) svc->handle_roll(player, *roll_id, *choice);
        });
        on(world, Opcode::CMSG_LOOT_MASTER_GIVE, [svc](Player& player, ByteBuffer& in) {
            const auto request = in.read_u32();
            const auto loot_id = in.read_u32();
            const auto slot = in.read_u8();
            const auto target = in.read_u64();
            if (request && loot_id && slot && target) svc->handle_master_give(player, *request, *loot_id, *slot, ObjectGuid{*target});
        });
    }

    std::shared_ptr<LootService> service_;
};

}  // namespace

std::unique_ptr<System> make_s12_loot() { return std::make_unique<LootSystem>(); }

}  // namespace tf::systems
