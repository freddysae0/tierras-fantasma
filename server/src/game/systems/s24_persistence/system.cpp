// Factory of system 24 · Persistencia (docs/sistemas/24-persistencia.md).
#include "game/systems/s24_persistence/persistence.hpp"

#include <memory>

namespace tf::systems {

std::unique_ptr<System> make_s24_persistence() { return std::make_unique<persistence::PersistenceSystem>(); }

}  // namespace tf::systems
