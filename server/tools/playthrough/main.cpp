// Plays the game from level 1 to 60 on the real server (playthrough.hpp).
//
//   tf_playthrough [--race 1-8] [--class 1-10] [--branch 0|1] [--seed n]
//                  [--from 1] [--until 60] [--hours 400] [--trace 1]
//
// Prints one row per level and the quests that could not be done, with the
// reason. Exit code 1 if it does not reach the level, or the end of the story.
#include "tools/playthrough/playthrough.hpp"

#include <cstdlib>
#include <exception>
#include <iostream>
#include <string>

int main(int argc, char** argv) {
    tf::playthrough::Options options;
    for (int i = 1; i + 1 < argc; i += 2) {
        const std::string name = argv[i];
        const int value = std::atoi(argv[i + 1]);
        if (name == "--race") options.race = static_cast<std::uint8_t>(value);
        else if (name == "--class") options.class_id = static_cast<std::uint8_t>(value);
        else if (name == "--branch") options.branch = value;
        else if (name == "--seed") options.seed = static_cast<std::uint32_t>(value);
        else if (name == "--from") options.from_level = static_cast<std::uint8_t>(value);
        else if (name == "--until") options.until_level = static_cast<std::uint8_t>(value);
        else if (name == "--hours") options.max_hours = value;
        else if (name == "--trace") options.trace = value != 0 ? &std::cerr : nullptr;
        else {
            std::cerr << "unknown option " << name << "\n";
            return 2;
        }
    }
    try {
        const auto report = tf::playthrough::play(options);
        tf::playthrough::print(std::cout, options, report);
        return report.level >= options.until_level && (options.until_level < 60 || report.story_missing.empty()) ? 0 : 1;
    } catch (const std::exception& e) {
        std::cerr << "playthrough: " << e.what() << "\n";
        return 2;
    }
}
