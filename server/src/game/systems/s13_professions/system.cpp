// Factory and installation of system 13 (docs/sistemas/13-profesiones-y-fabricacion.md).
#include "common/log.hpp"
#include "game/core/game_events.hpp"
#include "game/core/system.hpp"
#include "game/systems/s13_professions/professions.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <memory>

namespace tf::systems {

namespace {

class ProfessionsSystem final : public System {
public:
    std::string_view name() const override { return "s13_professions"; }

    bool install(World& world) override {
        auto& content = world.content();
        auto professions = content.load_merged("s13_professions/professions.json");
        auto recipes = content.load_merged("s13_professions/recipes.json");
        auto nodes = content.load_merged("s13_professions/nodes.json");
        auto stations = content.load("s13_professions/stations.json");
        if (!professions || !recipes || !nodes || !stations) {
            log::error("professions.content_missing");
            return false;
        }
        s13::Catalog catalog;
        const auto errors = catalog.load(*professions, *recipes, *nodes, *stations);
        for (const auto& error : errors) log::error("professions.content_invalid", {{"error", error}});
        if (!errors.empty()) return false;

        const auto& config = world.config();
        auto read = [&](const char* key, std::int64_t fallback, std::int64_t min, std::int64_t max) {
            return std::clamp(config.get_int(key, fallback), min, max);
        };
        s13::Settings settings;
        settings.realm_game_version = static_cast<std::uint8_t>(read("Professions.RealmGameVersion", 1, 1, 255));
        settings.max_vigor = static_cast<std::uint16_t>(read("Professions.VigorMax", 100, 1, 65535));
        settings.vigor_regen_ms = static_cast<std::uint32_t>(read("Professions.VigorRegenMs", 360'000, 1, 86'400'000));
        settings.gather_range = static_cast<float>(read("Professions.GatherRange", 2, 1, 20));
        settings.trainer_range = static_cast<float>(read("Professions.TrainerRange", 4, 1, 50));
        settings.station_range = static_cast<float>(read("Professions.StationRange", 3, 1, 50));
        settings.max_craft_repeat = static_cast<std::uint32_t>(read("Professions.MaxCraftRepeat", 20, 1, 255));
        settings.rng_seed = static_cast<std::uint64_t>(read("Professions.RngSeed", 0, 0, INT64_MAX));

        professions_ = std::make_shared<s13::Professions>(world, settings, std::move(catalog));
        world.services().provide<IProfessions>(professions_);
        world.characters().add_part(professions_->make_character_part());

        auto p = professions_;
        auto& opcodes = world.opcodes();
        opcodes.add(Opcode::CMSG_LEARN_PROFESSION, SessionState::in_world, [p](Session& s, Packet& pk) { p->handle_learn_profession(s, pk); });
        opcodes.add(Opcode::CMSG_UNLEARN_PROFESSION, SessionState::in_world, [p](Session& s, Packet& pk) { p->handle_unlearn_profession(s, pk); });
        opcodes.add(Opcode::CMSG_LEARN_RECIPE, SessionState::in_world, [p](Session& s, Packet& pk) { p->handle_learn_recipe(s, pk); });
        opcodes.add(Opcode::CMSG_GATHER, SessionState::in_world, [p](Session& s, Packet& pk) { p->handle_gather(s, pk); });
        opcodes.add(Opcode::CMSG_CRAFT, SessionState::in_world, [p](Session& s, Packet& pk) { p->handle_craft(s, pk); });
        opcodes.add(Opcode::CMSG_CRAFT_CANCEL, SessionState::in_world, [p](Session& s, Packet& pk) { p->handle_craft_cancel(s, pk); });

        world.events().subscribe<PlayerEnteredWorld>([p, &world](const PlayerEnteredWorld& e) {
            if (Player* player = world.find_player(e.player)) p->on_enter_world(*player);
        });
        return true;
    }

    void update(World& /*world*/, std::chrono::milliseconds elapsed) override { professions_->update(elapsed); }

private:
    std::shared_ptr<s13::Professions> professions_;
};

}  // namespace

std::unique_ptr<System> make_s13_professions() { return std::make_unique<ProfessionsSystem>(); }

}  // namespace tf::systems
