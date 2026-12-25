// IExperience (docs/sistemas/04-experiencia-y-niveles.md): the single entry
// point for experience (R2), rest, level-ups and the packets of the XP bar.
//
// Flow of one grant (spec, "Orden de aplicación"):
//   1. base from the source (the caller computes it: creature, region, recipe, breach)
//   2. + racial bonus (humans 5 %), floor
//   3. creatures only: + min(rest reserve, base); the reserve shrinks by that
//   4. add to the character; one grant may cross several levels; at the max level, XP stays 0
#pragma once

#include "game/core/contracts/s04_experience.hpp"
#include "game/systems/s04_experience/xp_rules.hpp"

#include <chrono>
#include <cstdint>
#include <set>

namespace tf {
class World;
}

namespace tf::s04 {

// Per-character state of this system (a component of Player).
struct XpState : Component {
    std::uint32_t xp = 0;            // XP inside the current level
    double rest_xp = 0.0;            // rested reserve (fractional: it grows a little every second)
    bool resting = false;            // in a rest area according to the server (rest_state)
    std::uint64_t rest_updated_at = 0;  // unix seconds of the last rest calculation (0 = never)
    std::set<std::uint32_t> discovered_regions;  // character_exploration
    bool in_world = false;           // PlayerEnteredWorld seen: the rest-area check applies
};

class Experience final : public IExperience {
public:
    Experience(World& world, XpRules rules);

    // --- IExperience ---
    std::uint32_t grant_xp(Player& player, std::uint32_t amount, XpSource source, std::uint32_t context = 0) override;
    std::uint32_t xp_for_next_level(std::uint8_t level) const override { return rules_.xp_for_next_level(level); }
    std::uint32_t creature_base_xp(std::uint8_t player_level, std::uint8_t creature_level) const override {
        return rules_.creature_base_xp(player_level, creature_level);
    }
    std::uint8_t gray_level(std::uint8_t player_level) const override { return rules_.gray_level(player_level); }
    std::uint8_t max_level() const override { return rules_.max_level; }
    std::uint32_t xp(const Player& player) const override;
    std::uint32_t rest_xp(const Player& player) const override;
    void set_level(Player& player, std::uint8_t level) override;

    // --- event handlers (system.cpp subscribes them) ---
    void on_enter_world(Player& player);
    void on_creature_killed(const CreatureKilled& event);
    void on_region_discovered(const RegionDiscovered& event);
    void on_resource_gathered(const ResourceGathered& event);
    void on_item_crafted(const ItemCrafted& event);
    // Every tick: checks the rest areas once per second.
    void update(std::chrono::milliseconds elapsed);

    // Unix seconds on the game clock: the real time at startup plus the world clock
    // (so tests can move it with TestWorld::advance()).
    std::uint64_t now_s() const;
    // Reserve after adding what was earned online since rest_updated_at (no mutation).
    double settled_rest(const Player& player, const XpState& state, std::uint64_t now) const;
    const XpRules& rules() const { return rules_; }

private:
    struct GroupShare {
        std::size_t size = 1;
        std::uint32_t bonus = 0;  // the part of the amount that comes from being a group
    };
    std::uint32_t grant(Player& player, std::uint32_t amount, XpSource source, std::uint64_t source_ref, GroupShare group = {});
    void settle_rest(Player& player, XpState& state);
    bool in_rest_area(const Player& player) const;
    void apply_level_change(Player& player, std::uint8_t old_level);
    void send_state(const Player& player);

    World& world_;
    XpRules rules_;
    std::uint64_t start_unix_s_;
    std::chrono::milliseconds since_rest_check_{0};
    std::uint64_t creature_grants_ = 0;  // for the 10 % sampling of the creature logs
};

}  // namespace tf::s04
