// Factory of system 02 · Personajes (docs/sistemas/02-personajes.md).
#include "game/core/system.hpp"
#include "game/systems/s02_characters/characters.hpp"
#include "game/world.hpp"

#include <memory>

namespace tf::systems {

namespace {

class CharactersSystem final : public System {
public:
    std::string_view name() const override { return "s02_characters"; }

    bool install(World& world) override {
        characters_ = std::make_shared<characters::Characters>(world);
        if (!characters_->install()) return false;
        world.services().provide<ICharacters>(characters_);
        return true;
    }

    void update(World&, std::chrono::milliseconds) override { characters_->update(); }
    void shutdown(World&) override { characters_->shutdown(); }

private:
    std::shared_ptr<characters::Characters> characters_;
};

}  // namespace

std::unique_ptr<System> make_s02_characters() { return std::make_unique<CharactersSystem>(); }

}  // namespace tf::systems
