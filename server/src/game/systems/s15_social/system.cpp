// System 15 · Social, grupos y hermandades (docs/sistemas/15-social-grupos-y-hermandades.md).
//
// install() reads the settings and the default guild ranks
// (server/data/s15_social/guild_ranks.json), loads groups and guilds from the
// characters database, provides ISocial, registers the CharacterPart of the
// contacts and the opcodes 0x0Fxx.
#include "common/log.hpp"
#include "game/core/contracts/s15_social.hpp"
#include "game/core/system.hpp"
#include "game/systems/s15_social/social.hpp"
#include "game/world.hpp"

#include <memory>
#include <string>

namespace tf::s15 {

namespace {

class SocialSystem final : public System {
public:
    std::string_view name() const override { return "s15_social"; }

    bool install(World& world) override {
        auto data = world.content().load("s15_social/guild_ranks.json");
        std::string error = "missing s15_social/guild_ranks.json";
        std::vector<GuildRank> ranks;
        if (data) ranks = parse_default_ranks(*data, error);
        if (ranks.empty()) {
            log::error("social.guild_ranks_invalid", {{"error", error}});
            return false;
        }
        social_ = std::make_shared<Social>(world, SocialSettings::from(world.config()), std::move(ranks));
        try {
            social_->load(world.characters_db().startup_connection());  // before the loop: allowed
        } catch (const std::exception& e) {
            log::error("social.load_failed", {{"error", e.what()}});
            return false;
        }
        world.services().provide<ISocial>(social_);
        world.characters().add_part(social_->character_part());
        social_->register_handlers();
        social_->subscribe_events();
        return true;
    }

    void update(World& /*world*/, std::chrono::milliseconds /*elapsed*/) override { social_->update(); }

private:
    std::shared_ptr<Social> social_;
};

}  // namespace

}  // namespace tf::s15

namespace tf::systems {
std::unique_ptr<System> make_s15_social() { return std::make_unique<s15::SocialSystem>(); }
}  // namespace tf::systems
