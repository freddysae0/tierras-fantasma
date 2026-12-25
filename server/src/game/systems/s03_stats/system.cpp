// System 03 · Atributos y recursos (docs/sistemas/03-atributos-y-recursos.md).
//
// install(): loads the tables of server/data/s03_stats/, provides IUnitStats,
// listens to the events that change totals or resources, registers the
// opcodes of shared/protocol/opcodes/03-stats.json and the CharacterPart that
// saves current health and resources (table character_stats).
#include "common/db/database.hpp"
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/game_events.hpp"
#include "game/core/system.hpp"
#include "game/systems/s03_stats/stats_data.hpp"
#include "game/systems/s03_stats/unit_stats.hpp"
#include "game/world.hpp"

#include <cmath>
#include <memory>

namespace tf::systems {

namespace {

using s03::StatsState;
using s03::UnitStatsService;

CharacterPart make_character_part() {
    CharacterPart part;
    part.name = "s03_stats";
    part.load = [](db::Database& db, ObjectGuid guid) -> CharacterPart::Apply {
        auto row = db.prepare("SELECT health, power, power_secondary, saved_at FROM character_stats WHERE guid = ?1");
        row.bind(1, static_cast<std::int64_t>(guid.counter()));
        if (!row.step()) return [](Player&) {};  // new character: starts full
        s03::SavedVitals saved;
        saved.health = static_cast<std::uint32_t>(row.column_int(0));
        saved.power = static_cast<std::uint32_t>(row.column_int(1));
        saved.secondary = static_cast<std::uint32_t>(row.column_int(2));
        saved.saved_at = row.column_int(3);
        return [saved](Player& player) {
            auto& state = player.get_or_add<StatsState>();
            state.restore = saved;
            state.initialized = false;  // re-initialised with these values on next use
        };
    };
    part.snapshot = [](const Player& player) -> CharacterPart::Write {
        const auto* state = player.get<StatsState>();
        if (!state || !state->initialized) return {};
        const auto guid = static_cast<std::int64_t>(player.guid().counter());
        const auto health = state->health;
        const auto power = static_cast<std::uint32_t>(std::floor(std::max(state->power, 0.0)));
        const auto secondary = state->secondary;
        return [=](db::Database& db) {
            db.prepare(
                  "INSERT OR REPLACE INTO character_stats (guid, health, power, power_secondary, saved_at)"
                  " VALUES (?1, ?2, ?3, ?4, ?5)")
                .bind(1, guid)
                .bind(2, health)
                .bind(3, power)
                .bind(4, secondary)
                .bind(5, db::unix_now())
                .run();
        };
    };
    part.erase = [](db::Database& db, ObjectGuid guid) {
        db.prepare("DELETE FROM character_stats WHERE guid = ?1").bind(1, static_cast<std::int64_t>(guid.counter())).run();
    };
    return part;
}

class StatsSystem final : public System {
public:
    std::string_view name() const override { return "s03_stats"; }

    bool install(World& world) override {
        if (!data_.load(world.content())) {
            log::error("system.install_failed", {{"system", "s03_stats"}, {"reason", "content"}});
            return false;
        }
        service_ = std::make_shared<UnitStatsService>(world, data_);
        world.services().provide<IUnitStats>(service_);
        world.characters().add_part(make_character_part());
        subscribe(world);
        register_opcodes(world);
        return true;
    }

    void update(World& /*world*/, std::chrono::milliseconds /*elapsed*/) override { service_->update(); }

private:
    void subscribe(World& world) {
        auto& events = world.events();
        auto svc = service_;
        events.subscribe<PlayerEnteredWorld>([&world, svc](const PlayerEnteredWorld& e) {
            if (Player* p = world.find_player(e.player)) svc->enter_world(*p);
        });
        events.subscribe<EntitySpawned>([&world, svc](const EntitySpawned& e) {  // from now on update() knows it
            if (Creature* creature = world.find_creature(e.entity)) svc->state(*creature);
        });
        // Health and resource only travel when they change: who starts seeing a
        // unit needs the current ones.
        events.subscribe<EntityShown>([&world, svc](const EntityShown& e) {
            Player* viewer = world.find_player(e.viewer);
            Entity* unit = world.find_entity(e.entity);
            if (viewer && unit) world.send_to(*viewer, svc->unit_health_packet(*unit, svc->state(*unit)));
        });
        events.subscribe<LevelUp>([&world, svc](const LevelUp& e) {
            if (Player* p = world.find_player(e.player)) svc->on_level_up(*p);
        });
        auto recalc = [&world, svc](ObjectGuid guid, std::string_view trigger) {
            if (Entity* unit = world.find_entity(guid)) svc->recalculate(*unit, trigger);
        };
        events.subscribe<ItemEquipped>([recalc](const ItemEquipped& e) { recalc(e.player, "equip"); });
        events.subscribe<ItemUnequipped>([recalc](const ItemUnequipped& e) { recalc(e.player, "equip"); });
        events.subscribe<AuraApplied>([recalc](const AuraApplied& e) { recalc(e.target, "aura"); });
        events.subscribe<AuraRemoved>([recalc](const AuraRemoved& e) { recalc(e.target, "aura"); });
        events.subscribe<DamageDealt>([svc](const DamageDealt& e) { svc->on_damage(e); });
        events.subscribe<EnteredCombat>([&world, svc](const EnteredCombat& e) {
            if (Entity* unit = world.find_entity(e.entity)) svc->set_combat(*unit, true);
        });
        events.subscribe<LeftCombat>([&world, svc](const LeftCombat& e) {
            if (Entity* unit = world.find_entity(e.entity)) svc->set_combat(*unit, false);
        });
        events.subscribe<PlayerResurrected>([&world, svc](const PlayerResurrected& e) {
            if (Player* p = world.find_player(e.player)) svc->on_resurrect(*p);
        });
        // Any action stands a sitting unit up.
        events.subscribe<SpellCast>([&world, svc](const SpellCast& e) {
            if (Entity* unit = world.find_entity(e.caster)) svc->stand_up(*unit);
        });
        events.subscribe<EntityMoved>([&world, svc](const EntityMoved& e) {
            if (Entity* unit = world.find_entity(e.entity)) svc->stand_up(*unit);
        });
    }

    void register_opcodes(World& world) {
        auto svc = service_;
        world.opcodes().add(Opcode::CMSG_REQUEST_STATS, SessionState::in_world, [&world, svc](Session& session, Packet&) {
            Player* player = world.player_of(session);
            if (!player) return;
            if (!svc->allow_stats_request(*player)) {
                metrics().increment("stats_request.rate_limited");
                return;
            }
            world.send_to(*player, svc->unit_stats_packet(*player));
            world.send_to(*player, svc->unit_health_packet(*player, svc->state(*player)));
        });
        world.opcodes().add(Opcode::CMSG_STAND_STATE_CHANGE, SessionState::in_world, [&world, svc](Session& session, Packet& packet) {
            Player* player = world.player_of(session);
            const auto state = packet.payload.read_u8();
            if (!player || !state || *state > static_cast<std::uint8_t>(StandState::STAND_STATE_SIT)) {
                metrics().increment("stand_state.malformed");
                return;
            }
            svc->request_stand_state(*player, static_cast<StandState>(*state));
        });
    }

    s03::StatsData data_;
    std::shared_ptr<UnitStatsService> service_;
};

}  // namespace

std::unique_ptr<System> make_s03_stats() { return std::make_unique<StatsSystem>(); }

}  // namespace tf::systems
