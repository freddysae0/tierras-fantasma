// System 19 · GM y moderación (docs/sistemas/19-gm-y-moderacion.md).
//
// install() loads the data, provides ICommands and IModeration, registers the
// built-in commands, the ticket/report opcodes and the GM state CharacterPart.
// update() runs the lines typed in the server console (game/core/console_input)
// with console level, and the ticket alerts.
#include "common/log.hpp"
#include "game/core/character_store.hpp"
#include "game/core/console_input.hpp"
#include "game/core/system.hpp"
#include "game/systems/s19_moderation/moderation.hpp"
#include "game/world.hpp"

#include <memory>

namespace tf {

namespace {

class ModerationSystem final : public System {
public:
    std::string_view name() const override { return "s19_moderation"; }

    bool install(World& world) override {
        moderation_ = std::make_shared<moderation::Moderation>(world);
        std::string error;
        if (!moderation_->load(error)) {
            log::error("moderation.data_invalid", {{"error", error}});
            return false;
        }
        moderation_->register_builtin_commands();
        moderation_->register_opcodes();
        moderation_->subscribe_events();
        world.characters().add_part(moderation_->character_part());
        world.services().provide<ICommands>(moderation_);
        world.services().provide<IModeration>(moderation_);
        return true;
    }

    void update(World&, std::chrono::milliseconds elapsed) override {
        for (const auto& line : console_input().take()) {
            CommandContext context;  // session nullptr = the console (R11)
            std::string output;
            if (!moderation_->execute(line, context, output)) log::info("console.not_a_command", {});
        }
        moderation_->update(elapsed);
    }

private:
    std::shared_ptr<moderation::Moderation> moderation_;
};

}  // namespace

namespace systems {
std::unique_ptr<System> make_s19_moderation() { return std::make_unique<ModerationSystem>(); }
}  // namespace systems

}  // namespace tf
