// System 04 · Experience and levels (docs/sistemas/04-experiencia-y-niveles.md).
//
// install(): loads the curve and rules (R1: a missing level aborts startup),
// provides IExperience, listens to the events that give XP and registers the
// CharacterPart of character_experience + character_exploration.
#include "common/db/database.hpp"
#include "common/log.hpp"
#include "game/core/system.hpp"
#include "game/systems/s04_experience/experience.hpp"
#include "game/world.hpp"

#include <memory>

namespace tf::systems {

namespace {

using s04::Experience;
using s04::XpState;

CharacterPart make_character_part(std::shared_ptr<Experience> experience) {
    CharacterPart part;
    part.name = "s04_experience";
    part.load = [](db::Database& db, ObjectGuid guid) -> CharacterPart::Apply {
        const auto id = static_cast<std::int64_t>(guid.counter());
        XpState loaded;
        bool has_row = false;
        auto row = db.prepare("SELECT xp, rest_xp, rest_state, rest_updated_at FROM character_experience WHERE guid = ?1");
        row.bind(1, id);
        if (row.step()) {
            has_row = true;
            loaded.xp = static_cast<std::uint32_t>(row.column_int(0));
            loaded.rest_xp = static_cast<double>(row.column_int(1));
            loaded.resting = row.column_int(2) != 0;
            loaded.rest_updated_at = static_cast<std::uint64_t>(row.column_int(3));
        }
        auto regions = db.prepare("SELECT region_id FROM character_exploration WHERE guid = ?1");
        regions.bind(1, id);
        while (regions.step()) loaded.discovered_regions.insert(static_cast<std::uint32_t>(regions.column_int(0)));
        return [loaded, has_row](Player& player) {
            auto& state = player.get_or_add<XpState>();
            if (has_row) {
                state.xp = loaded.xp;
                state.rest_xp = loaded.rest_xp;
                state.resting = loaded.resting;
                state.rest_updated_at = loaded.rest_updated_at;
            }
            state.discovered_regions = loaded.discovered_regions;
        };
    };
    part.snapshot = [experience](const Player& player) -> CharacterPart::Write {
        const auto id = static_cast<std::int64_t>(player.guid().counter());
        XpState copy;
        if (const auto* state = player.get<XpState>()) {
            const auto now = experience->now_s();
            copy.xp = state->xp;
            copy.rest_xp = experience->settled_rest(player, *state, now);
            copy.resting = state->resting;
            copy.rest_updated_at = state->rest_updated_at == 0 ? 0 : now;
            copy.discovered_regions = state->discovered_regions;
        }
        const auto discovered_at = db::unix_now();
        return [id, copy, discovered_at](db::Database& db) {
            db.prepare("INSERT OR REPLACE INTO character_experience (guid, xp, rest_xp, rest_state, rest_updated_at)"
                       " VALUES (?1, ?2, ?3, ?4, ?5)")
                .bind(1, id)
                .bind(2, static_cast<std::int64_t>(copy.xp))
                .bind(3, static_cast<std::int64_t>(copy.rest_xp))
                .bind(4, copy.resting ? 1 : 0)
                .bind(5, static_cast<std::int64_t>(copy.rest_updated_at))
                .run();
            auto insert = db.prepare(
                "INSERT OR IGNORE INTO character_exploration (guid, region_id, discovered_at) VALUES (?1, ?2, ?3)");
            for (const auto region : copy.discovered_regions) {
                insert.bind(1, id).bind(2, region).bind(3, discovered_at);
                insert.run();
                insert.reset();
            }
        };
    };
    part.erase = [](db::Database& db, ObjectGuid guid) {
        const auto id = static_cast<std::int64_t>(guid.counter());
        db.prepare("DELETE FROM character_experience WHERE guid = ?1").bind(1, id).run();
        db.prepare("DELETE FROM character_exploration WHERE guid = ?1").bind(1, id).run();
    };
    return part;
}

class ExperienceSystem final : public System {
public:
    std::string_view name() const override { return "s04_experience"; }

    bool install(World& world) override {
        const auto max_level = world.config().get_int("Experience.MaxPlayerLevel", 60);
        if (max_level < 2 || max_level > 255) {
            log::error("config.invalid", {{"key", "Experience.MaxPlayerLevel"}, {"value", max_level}});
            return false;
        }
        auto rules = s04::XpRules::load(world.content(), static_cast<std::uint8_t>(max_level));
        if (!rules) {
            for (const auto& error : world.content().errors()) log::error("s04.content_invalid", {{"detail", error}});
            return false;
        }
        experience_ = std::make_shared<Experience>(world, std::move(*rules));
        world.services().provide<IExperience>(experience_);
        world.characters().add_part(make_character_part(experience_));

        auto experience = experience_;
        auto& events = world.events();
        events.subscribe<PlayerEnteredWorld>([&world, experience](const PlayerEnteredWorld& e) {
            if (Player* player = world.find_player(e.player)) experience->on_enter_world(*player);
        });
        events.subscribe<CreatureKilled>([experience](const CreatureKilled& e) { experience->on_creature_killed(e); });
        events.subscribe<RegionDiscovered>([experience](const RegionDiscovered& e) { experience->on_region_discovered(e); });
        events.subscribe<ResourceGathered>([experience](const ResourceGathered& e) { experience->on_resource_gathered(e); });
        events.subscribe<ItemCrafted>([experience](const ItemCrafted& e) { experience->on_item_crafted(e); });
        return true;
    }

    void update(World& /*world*/, std::chrono::milliseconds elapsed) override { experience_->update(elapsed); }

private:
    std::shared_ptr<Experience> experience_;
};

}  // namespace

std::unique_ptr<System> make_s04_experience() { return std::make_unique<ExperienceSystem>(); }

}  // namespace tf::systems
