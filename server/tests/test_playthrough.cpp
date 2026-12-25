// A character of each side plays the first ten levels by itself with the real
// data (odd/tasks/juego-completo.md, S3 and S4). The whole way to 60 and the
// end of the story take minutes: tools/playthrough does that.
#include "game/core/contracts/s08_creatures.hpp"
#include "game/core/contracts/s12_loot.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/systems/s16_quests/quests.hpp"
#include "tests/support/test_world.hpp"
#include "tf_test.hpp"
#include "tools/playthrough/playthrough.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <set>

namespace {

void plays_the_first_ten_levels(std::uint8_t race, std::uint8_t class_id, int branch) {
    tf::playthrough::Options options;
    options.race = race;
    options.class_id = class_id;
    options.branch = branch;
    options.until_level = 10;
    options.max_hours = 20;
    const auto report = tf::playthrough::play(options);
    TF_CHECK_EQ(static_cast<int>(report.level), 10);
    TF_CHECK(report.quests >= 10);
    TF_CHECK(report.quest_xp_pct() >= 30.0);           // with quests, not only killing
    TF_CHECK(report.longest_stall_minutes <= 45.0);
    // Dying three times on a quest is bad luck; not being able to do it, a mistake.
    TF_CHECK(std::all_of(report.problems.begin(), report.problems.end(), [](const auto& problem) { return problem.reason.find("muere") != std::string::npos; }));
    if (report.level != 10 || !report.problems.empty() || report.longest_stall_minutes > 45.0) tf::playthrough::print(std::cerr, options, report);
}

}  // namespace

// The rules that place the creatures can leave a quest without them: only the
// real world, with its coasts and its places, says how many there are.
TF_TEST(playthrough_every_quest_has_enough_creatures_in_the_world) {
    tf::test::TestWorld tw({"*"});
    TF_CHECK(tw.installed_ok());
    tw.tick();
    auto& services = tw.world().services();
    const auto& creatures = *services.get<tf::ICreatures>();
    const auto& loot = *services.get<tf::ILoot>();
    auto in_a_dungeon = [](std::uint32_t entry) { return entry >= 3100 && entry < 3900; };
    for (const auto* quest : static_cast<tf::s16::QuestService&>(*services.get<tf::IQuests>()).catalog().all()) {
        if (!quest->start_items.empty() || quest->brecha_task) continue;
        for (const auto& objective : quest->objectives) {
            std::size_t found = 0, possible = 0;
            bool asked = false;
            // Another quest gives it (the dilemma of a prologue): the creature is only a second chance.
            const auto& all = static_cast<tf::s16::QuestService&>(*services.get<tf::IQuests>()).catalog().all();
            if (objective.type == tf::s16::ObjectiveType::collect && std::any_of(all.begin(), all.end(), [&](const auto* other) {
                    return std::any_of(other->fixed_rewards.begin(), other->fixed_rewards.end(), [&](const auto& r) { return r.item == objective.target; });
                })) continue;
            for (const auto entry : creatures.entries()) {
                const auto* info = creatures.info(entry);
                const bool wanted = objective.type == tf::s16::ObjectiveType::kill ? entry == objective.target
                                    : objective.type == tf::s16::ObjectiveType::collect && info->loot_id != 0 && loot.can_drop(info->loot_id, objective.target);
                if (!wanted) continue;
                asked = true;
                found += in_a_dungeon(entry) ? 100 : creatures.spawn_positions(entry).size();
                possible += in_a_dungeon(entry) || info->min_level <= quest->level_for(60) + 4;
            }
            const auto needed = std::min<std::size_t>(objective.count, 6);
            const bool alone = objective.type == tf::s16::ObjectiveType::kill && objective.count == 1;
            if (asked && found < (alone ? 1 : needed)) std::cerr << "    quest " << quest->id << ": " << found << " creatures for " << objective.count << "\n";
            TF_CHECK(!asked || found >= (alone ? 1 : needed));
            if (asked && possible == 0) std::cerr << "    quest " << quest->id << " of level " << static_cast<int>(quest->quest_level) << ": its creatures are too strong\n";
            TF_CHECK(!asked || possible > 0);
        }
    }
}

// Somebody closed in by houses, water or other people cannot give a quest.
TF_TEST(playthrough_every_quest_npc_can_be_reached_on_foot) {
    tf::test::TestWorld tw({"*"});
    tw.tick();
    auto& services = tw.world().services();
    const auto& creatures = *services.get<tf::ICreatures>();
    const auto& terrain = *services.get<tf::ITerrain>();
    std::set<std::uint32_t> people;
    for (const auto* quest : static_cast<tf::s16::QuestService&>(*services.get<tf::IQuests>()).catalog().all()) {
        people.insert({quest->starter_npc, quest->ender_npc});
        for (const auto& objective : quest->objectives) {
            if (objective.type == tf::s16::ObjectiveType::talk) people.insert(objective.target);
        }
    }
    for (const auto entry : people) {
        for (const auto& at : creatures.spawn_positions(entry)) {
            std::set<std::pair<int, int>> seen;
            std::vector<std::pair<int, int>> tiles;
            auto visit = [&](int x, int y) {
                if (terrain.is_walkable(at.map_id, static_cast<float>(x) + 0.5f, static_cast<float>(y) + 0.5f) && seen.insert({x, y}).second) tiles.push_back({x, y});
            };
            const int cx = static_cast<int>(at.x), cy = static_cast<int>(at.y);
            for (int dx = -1; dx <= 1; ++dx) {
                for (int dy = -1; dy <= 1; ++dy) visit(cx + dx, cy + dy);
            }
            bool out = false;  // twenty tiles away
            for (std::size_t i = 0; i < tiles.size() && !out; ++i) {
                const auto [x, y] = tiles[i];
                out = std::hypot(x - cx, y - cy) >= 20.0;
                for (const auto& [dx, dy] : {std::pair{1, 0}, std::pair{-1, 0}, std::pair{0, 1}, std::pair{0, -1}}) visit(x + dx, y + dy);
            }
            if (!out) std::cerr << "    npc " << entry << " at " << at.x << "," << at.y << ": closed in " << tiles.size() << " tiles\n";
            TF_CHECK(out);
        }
    }
}

TF_TEST(playthrough_a_human_of_the_seal_reaches_level_10) { plays_the_first_ten_levels(1, 1, 0); }
TF_TEST(playthrough_a_troll_of_the_veil_reaches_level_10) { plays_the_first_ten_levels(6, 3, 1); }
