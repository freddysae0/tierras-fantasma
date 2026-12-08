// Service registry: how one system calls another without depending on its code.
//
// The interfaces (contracts) live in game/core/contracts/, one file per system.
// The owner system provides the implementation in install():
//     world.services().provide<IInventory>(std::make_shared<Inventory>(world));
// Any other system asks for it *when it needs it* (not in install, so the
// installation order does not matter):
//     if (auto* inventory = world.services().get<IInventory>()) inventory->add_item(...);
// get() returns nullptr while nobody provides it; tests provide fakes.
#pragma once

#include <memory>
#include <typeindex>
#include <unordered_map>

namespace tf {

class ServiceRegistry {
public:
    template <class I>
    void provide(std::shared_ptr<I> implementation) {
        services_[std::type_index(typeid(I))] = std::shared_ptr<void>(implementation, implementation.get());
    }

    template <class I>
    I* get() const {
        auto it = services_.find(std::type_index(typeid(I)));
        return it == services_.end() ? nullptr : static_cast<I*>(it->second.get());
    }

private:
    std::unordered_map<std::type_index, std::shared_ptr<void>> services_;
};

}  // namespace tf
