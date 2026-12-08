// Typed event bus: one system publishes a fact, any other reacts to it,
// without knowing each other. All on the world thread, synchronously.
//
//     world.events().subscribe<CreatureKilled>([](const CreatureKilled& e) { ... });
//     world.events().publish(CreatureKilled{...});
//
// The events every system may need are declared in game/core/game_events.hpp
// (a shared contract). A system can also declare its own events in its folder.
#pragma once

#include <functional>
#include <memory>
#include <typeindex>
#include <unordered_map>
#include <vector>

namespace tf {

class EventBus {
public:
    template <class E>
    void subscribe(std::function<void(const E&)> handler) {
        auto& list = handlers_[std::type_index(typeid(E))];
        list.push_back([h = std::move(handler)](const void* e) { h(*static_cast<const E*>(e)); });
    }

    template <class E>
    void publish(const E& event) const {
        auto it = handlers_.find(std::type_index(typeid(E)));
        if (it == handlers_.end()) return;
        for (const auto& handler : it->second) handler(&event);
    }

private:
    std::unordered_map<std::type_index, std::vector<std::function<void(const void*)>>> handlers_;
};

}  // namespace tf
