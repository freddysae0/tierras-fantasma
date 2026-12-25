// System 08 · Criaturas y PNJ (docs/sistemas/08-criaturas-y-pnj.md).
//
//   install: loads and validates server/data/s08_creatures/*.json (no start if
//            a template is wrong, R1), provides ICreatures, listens to
//            CreatureKilled and DamageDealt, registers the gossip and query opcodes.
//   update:  first tick -> spawn points (saved respawn timers first); then the
//            AI of every creature, corpses, respawns and gossip distances.
//   shutdown: saves the respawn timers of more than 60 s (R7).
#include "common/log.hpp"
#include "game/core/system.hpp"
#include "game/systems/s08_creatures/creatures.hpp"
#include "game/world.hpp"

#include <memory>

namespace tf {
namespace {

using s08::CreaturesService;

float config_float(const Config& config, const std::string& key, float fallback) {
    const auto text = config.get_string(key, "");
    if (text.empty()) return fallback;
    try {
        return std::stof(text);
    } catch (const std::exception&) {
        log::warn("creatures.bad_config", {{"key", key}});
        return fallback;
    }
}

class CreaturesSystem final : public System {
public:
    std::string_view name() const override { return "s08_creatures"; }

    bool install(World& world) override {
        s08::ContentFiles files;
        const std::pair<const char*, nlohmann::json*> sources[] = {
            {"s08_creatures/creature_templates.json", &files.templates},
            {"s08_creatures/creature_ranks.json", &files.ranks},
            {"s08_creatures/creature_damage.json", &files.damage},
            {"s08_creatures/gossip_menus.json", &files.gossip},
            {"s08_creatures/creature_spawns.json", &files.spawns},
            {"s06_spells/trainers.json", &files.trainers}};
        for (const auto& [path, target] : sources) {
            auto data = world.content().load_merged(path);
            if (!data) {
                log::error("creatures.content_missing", {{"file", path}});
                return false;
            }
            *target = std::move(*data);
        }
        s08::CreatureData data;
        std::vector<std::string> errors;
        if (!data.load(files, errors)) {
            for (const auto& error : errors) log::error("content.creature_invalid", {{"problem", error}});
            return false;
        }
        log::info("creatures.loaded", {{"templates", data.templates().size()},
                                       {"fixed_spawns", data.fixed_spawns().size()},
                                       {"spawn_rules", data.rules().size()}});

        const Config& config = world.config();
        s08::Settings settings;
        settings.corpse_ms = static_cast<std::uint32_t>(config.get_int("Creatures.CorpseSeconds", 300) * 1000);
        settings.looted_corpse_ms = static_cast<std::uint32_t>(config.get_int("Creatures.LootedCorpseSeconds", 60) * 1000);
        settings.sleep_radius = config_float(config, "Creatures.SleepRadius", settings.sleep_radius);
        settings.interact_range = config_float(config, "Creatures.InteractRange", settings.interact_range);
        settings.gossip_close_range = config_float(config, "Creatures.GossipCloseRange", settings.gossip_close_range);
        settings.stealth_front = config_float(config, "Creatures.StealthFront", settings.stealth_front);
        settings.stealth_per_level = config_float(config, "Creatures.StealthPerLevel", settings.stealth_per_level);
        settings.stealth_behind = config_float(config, "Creatures.StealthBehind", settings.stealth_behind);
        settings.seed = static_cast<std::uint64_t>(config.get_int("Creatures.Seed", 1347));
        settings.world_map = static_cast<std::uint32_t>(config.get_int("Creatures.WorldMap", 0));

        service_ = std::make_shared<CreaturesService>(world, std::move(data), settings);
        world.services().provide<ICreatures>(service_);

        auto service = service_;
        world.events().subscribe<CreatureKilled>([service](const CreatureKilled& e) { service->on_killed(e); });
        world.events().subscribe<DamageDealt>([service](const DamageDealt& e) { service->on_damage(e); });
        world.events().subscribe<SessionClosed>([service](const SessionClosed& e) { service->forget_session(e.session_id); });
        world.opcodes().add(Opcode::CMSG_GOSSIP_HELLO, SessionState::in_world,
                            [service](Session& s, Packet& p) { service->handle_gossip_hello(s, p); });
        world.opcodes().add(Opcode::CMSG_GOSSIP_SELECT_OPTION, SessionState::in_world,
                            [service](Session& s, Packet& p) { service->handle_gossip_select(s, p); });
        world.opcodes().add(Opcode::CMSG_CREATURE_QUERY, SessionState::in_world,
                            [service](Session& s, Packet& p) { service->handle_creature_query(s, p); });
        return true;
    }

    void update(World& /*world*/, std::chrono::milliseconds elapsed) override { service_->update(elapsed); }
    void shutdown(World& /*world*/) override { service_->shutdown(); }

private:
    std::shared_ptr<CreaturesService> service_;
};

}  // namespace

namespace systems {
std::unique_ptr<System> make_s08_creatures() { return std::make_unique<CreaturesSystem>(); }
}  // namespace systems

}  // namespace tf
