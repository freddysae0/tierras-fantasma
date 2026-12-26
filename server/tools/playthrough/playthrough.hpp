// A character that plays the whole game by itself on the real server: every
// system, the real data and the messages of the client (odd/tasks/juego-completo.md,
// S3 and S4). It takes quests, fights, loots, wears the best it finds, learns
// from its trainer and goes on, from level 1 to 60 and to the end of the story.
//
// What is not real, so that it takes minutes and not days:
//   - time: the world runs as fast as it can, with longer ticks out of combat;
//   - long ways: it waits the time they would take and appears close to the
//     place, then walks the last tiles with CMSG_MOVE_INPUT;
//   - the fights of the dungeons, which have their own tests: everything in a
//     copy falls at once and only its time is counted.
// Combat, loot, experience, money and quests are always the server's.
#pragma once

#include <cstddef>
#include <cstdint>
#include <ostream>
#include <string>
#include <vector>

namespace tf::playthrough {

struct Options {
    std::uint8_t race = 1;
    std::uint8_t class_id = 1;
    std::uint32_t seed = 1;
    std::uint8_t from_level = 1;  // to look at one stretch: dressed, trained and with the earlier quests done
    std::uint8_t until_level = 60;
    int branch = 0;             // which quest of every dilemma: 0 = the first, 1 = the second
    bool story = true;          // with until_level 60: go on until the main story is over
    double max_hours = 400.0;   // of the game: it gives up then
    std::ostream* trace = nullptr;  // every decision, to see why it got stuck
};

struct LevelRow {
    std::uint8_t level = 1;
    double hours = 0;        // of the game, when the level was reached
    double quest_xp = 0;     // experience of quests inside the level
    double total_xp = 0;
    int deaths = 0;
    int quests = 0;
    int kills = 0;
    double grind_minutes = 0;  // killing only because there was nothing else to do
    double travel_minutes = 0;
};

struct Problem {
    std::uint32_t quest_id = 0;
    bool story = false;      // a quest of the main story
    std::string reason;
};

struct Report {
    std::vector<LevelRow> levels;    // one row per level played
    std::vector<Problem> problems;   // quests that could not be taken, completed or turned in
    std::uint8_t level = 1;
    double hours = 0;
    int deaths = 0;
    int chained_deaths = 0;  // less than 6 minutes after another one
    int quests = 0;
    int voyages = 0;  // ships taken
    int story_done = 0, story_total = 0;
    std::vector<std::uint32_t> story_missing;
    double longest_stall_minutes = 0;  // without anything to do but killing
    std::uint8_t stall_level = 0;
    std::vector<std::string> notes;
    double quest_xp_pct() const;
};

Report play(const Options& options);
void print(std::ostream& out, const Options& options, const Report& report);

}  // namespace tf::playthrough
