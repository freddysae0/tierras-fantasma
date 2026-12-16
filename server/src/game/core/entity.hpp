// Entities of the world: players, creatures, objects on the ground.
//
// Like Object/Unit/Player in the WoW emulators, but each system keeps its own
// data in a *component* instead of adding fields to Player:
//
//     struct XpState : tf::Component { std::uint32_t xp = 0; };   // in systems/s04_experience
//     player.add<XpState>().xp += 50;
//     if (auto* xp = player.get<XpState>()) ...
//
// So 24 systems can grow in parallel without all editing the same class.
// Only data that almost every system needs lives directly in Player/Creature.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <typeindex>
#include <unordered_map>

namespace tf {

// 64-bit guid: high 8 bits = type, low 56 bits = counter (like ObjectGuid).
enum class GuidType : std::uint8_t { none = 0, player = 1, creature = 2, item = 3, game_object = 4, corpse = 5 };

struct ObjectGuid {
    std::uint64_t raw = 0;

    static ObjectGuid make(GuidType type, std::uint64_t counter) {
        return {(static_cast<std::uint64_t>(type) << 56) | (counter & 0x00FF'FFFF'FFFF'FFFFull)};
    }
    GuidType type() const { return static_cast<GuidType>(raw >> 56); }
    std::uint64_t counter() const { return raw & 0x00FF'FFFF'FFFF'FFFFull; }
    bool empty() const { return raw == 0; }
    auto operator<=>(const ObjectGuid&) const = default;
};

struct ObjectGuidHash {
    std::size_t operator()(ObjectGuid g) const { return std::hash<std::uint64_t>{}(g.raw); }
};

// Facing for the LPC animations, in the order of the protocol (the `facing`
// u8 of SMSG_LOGIN_VERIFY_WORLD, SMSG_OBJECT_CREATE...): 0 down, 1 left,
// 2 right, 3 up.
enum class Facing : std::uint8_t { south = 0, west = 1, east = 2, north = 3 };

// Continuous position: 1 unit = 1 tile of 32 x 32 pixels.
struct Position {
    std::uint32_t map_id = 0;
    float x = 0.0f;
    float y = 0.0f;
    Facing facing = Facing::south;
};

enum class Faction : std::uint8_t { none = 0, seal = 1, veil = 2 };  // Sello, Velo

struct Component {
    virtual ~Component() = default;
};

class Entity {
public:
    explicit Entity(ObjectGuid guid) : guid_(guid) {}
    virtual ~Entity() = default;
    Entity(const Entity&) = delete;
    Entity& operator=(const Entity&) = delete;

    ObjectGuid guid() const { return guid_; }

    Position position;
    float radius = 0.4f;  // for edge-to-edge distances (05, 21)

    template <class T, class... Args>
    T& add(Args&&... args) {
        auto component = std::make_unique<T>(std::forward<Args>(args)...);
        T& ref = *component;
        components_[std::type_index(typeid(T))] = std::move(component);
        return ref;
    }
    template <class T>
    T* get() {
        auto it = components_.find(std::type_index(typeid(T)));
        return it == components_.end() ? nullptr : static_cast<T*>(it->second.get());
    }
    template <class T>
    const T* get() const {
        auto it = components_.find(std::type_index(typeid(T)));
        return it == components_.end() ? nullptr : static_cast<const T*>(it->second.get());
    }
    // Returns the component, creating it with default values if missing.
    template <class T>
    T& get_or_add() {
        if (T* existing = get<T>()) return *existing;
        return add<T>();
    }
    template <class T>
    void remove() {
        components_.erase(std::type_index(typeid(T)));
    }

private:
    ObjectGuid guid_;
    std::unordered_map<std::type_index, std::unique_ptr<Component>> components_;
};

// A character in the world. Fields from docs/sistemas/02-personajes.md that
// nearly every system reads; everything else goes in components.
class Player : public Entity {
public:
    using Entity::Entity;

    std::uint64_t session_id = 0;  // the Session that controls it
    std::uint32_t account_id = 0;
    std::string name;
    std::uint8_t race_id = 0;   // race_template.race_id
    std::uint8_t class_id = 0;  // class_template.class_id
    std::uint8_t gender = 0;
    std::uint8_t level = 1;
    Faction faction = Faction::none;
};

// A creature or NPC instance (docs/sistemas/08-criaturas-y-pnj.md).
class Creature : public Entity {
public:
    using Entity::Entity;

    std::uint32_t entry = 0;  // creature_template id
    std::uint8_t level = 1;
    Faction faction = Faction::none;  // none = monster / neutral
};

// --- Added by system 21 (movement and visibility) --------------------------

// What a character looks like (the 6 appearance fields of CMSG_CHAR_CREATE).
// System 02 fills it when the character enters the world (an NPC's comes from
// its template, CreatureInfo::appearance); 21 sends it in
// SMSG_OBJECT_CREATE. Missing = all zeros.
struct Appearance : Component {
    std::uint8_t body_type = 0;
    std::uint8_t skin_tone = 0;
    std::uint8_t head = 0;
    std::uint8_t hair_style = 0;
    std::uint8_t hair_color = 0;
    std::uint8_t beard = 0;
};

// Facing on the wire (SMSG_LOGIN_VERIFY_WORLD, SMSG_OBJECT_CREATE,
// SMSG_MOVE_UPDATE): 0 down, 1 left, 2 right, 3 up. The Facing enum now has
// the same values, but keep converting with these two functions: they are
// the single place that knows the wire format.
inline std::uint8_t facing_to_wire(Facing facing) {
    switch (facing) {
        case Facing::south: return 0;
        case Facing::west: return 1;
        case Facing::east: return 2;
        case Facing::north: return 3;
    }
    return 0;
}

inline Facing facing_from_wire(std::uint8_t value) {
    switch (value) {
        case 1: return Facing::west;
        case 2: return Facing::east;
        case 3: return Facing::north;
        default: return Facing::south;
    }
}

}  // namespace tf
