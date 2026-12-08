// Server console: lines typed in the worldserver's terminal.
//
// A background thread blocks on stdin and queues each line; the world thread
// takes them once per tick (system 19 runs them as GM commands with console
// level). The tick never waits for the keyboard.
//
//     tf::console_input().start_stdin_reader();      // main.cpp
//     for (auto& line : tf::console_input().take()) ...   // every tick
#pragma once

#include <mutex>
#include <string>
#include <vector>

namespace tf {

class ConsoleInput {
public:
    // Starts the reader thread once (detached: it ends at EOF or with the process).
    void start_stdin_reader();
    void push(std::string line);      // reader thread and tests
    std::vector<std::string> take();  // world thread

private:
    std::mutex mutex_;
    std::vector<std::string> lines_;
    bool started_ = false;
};

ConsoleInput& console_input();

}  // namespace tf
