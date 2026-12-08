#include "game/core/console_input.hpp"

#include <iostream>
#include <thread>

namespace tf {

void ConsoleInput::start_stdin_reader() {
    {
        std::lock_guard lock(mutex_);
        if (started_) return;
        started_ = true;
    }
    std::thread([this] {
        std::string line;
        while (std::getline(std::cin, line)) {
            if (!line.empty() && line.back() == '\r') line.pop_back();
            if (!line.empty()) push(line);
        }
    }).detach();
}

void ConsoleInput::push(std::string line) {
    std::lock_guard lock(mutex_);
    lines_.push_back(std::move(line));
}

std::vector<std::string> ConsoleInput::take() {
    std::lock_guard lock(mutex_);
    return std::exchange(lines_, {});
}

ConsoleInput& console_input() {
    static ConsoleInput instance;
    return instance;
}

}  // namespace tf
