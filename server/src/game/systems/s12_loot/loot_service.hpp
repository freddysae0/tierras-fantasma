// The loot of corpses and the direct rewards (docs/sistemas/12-botin.md). How a
// group shares a corpse (turns, rolls, master looter) is in loot_sharing.cpp.
//
// Corpse loot, like Loot/LootItem in the WoW emulators, lives only in memory:
//
//   CreatureKilled -> generate (seeded roll for whoever tapped it)
//   CMSG_LOOT      -> open the window (alive, <= 2 tiles, with rights)
//   CMSG_AUTOSTORE_LOOT_ITEM / CMSG_LOOT_MONEY / CMSG_AUTOLOOT_ALL -> IInventory / IMoney
//   CMSG_LOOT_RELEASE, walking away, expiry -> close; empty or expired -> LootCleared
//
// grant() gives items and money straight to a player (quests, breaches): what
// does not fit goes by system mail (IMail of 11) or, without
// mail, to a pending box saved with the character and retried later.
#pragma once

#include "common/config.hpp"
#include "common/opcodes.hpp"
#include "common/packet.hpp"
#include "game/core/character_store.hpp"
#include "game/core/contracts/s12_loot.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s12_loot/loot_tables.hpp"

#include <cstdint>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

namespace tf {
class World;
}

namespace tf::loot {

struct LootConfig {
    float open_range = 2.0f;  // tiles, centre to centre (R9)
    float keep_range = 3.0f;  // the window closes beyond this
    std::uint64_t corpse_ms = 300'000;       // R10
    std::uint64_t free_for_all_ms = 0;       // 0 = exclusive until it expires
    std::uint64_t pending_retry_ms = 5'000;  // grant() leftovers
    std::uint64_t roll_ms = 60'000;          // R21: time to choose in a roll
    std::string realm_version = "0.1";       // R5
    std::uint64_t random_seed = 0;           // 0 = a new one every start
};

LootConfig config_from(const Config& config);

constexpr std::uint8_t kMoneySlot = 255;  // loot_slot of the money in SMSG_LOOT_ACTION_FAILED
constexpr std::size_t kMaxLootEntries = 16;  // R6, money included
constexpr std::size_t kMaxMailAttachments = 12;  // per system letter (11)

struct LootSlot {
    std::uint32_t item_id = 0;
    std::uint32_t count = 0;
    LootSlotState state = LootSlotState::LOOT_SLOT_AVAILABLE;
    std::uint32_t quest = 0;  // only for whoever has this quest
    bool good = false;        // of the threshold or better: rolled, or given by the master
    ObjectGuid winner;        // while ASSIGNED
};

struct CorpseLoot {
    std::uint32_t loot_id = 0;  // runtime id of this loot (the window's id)
    ObjectGuid corpse;
    Position position;
    std::uint32_t table_id = 0;
    std::uint64_t seed = 0;
    ObjectGuid owner;                 // tapped_by
    // How it is shared, fixed when it dies (R17, R27).
    LootMethod method = LootMethod::LOOT_FREE;
    std::uint8_t threshold = 0;
    std::uint32_t group_id = 0;
    ObjectGuid master;
    std::vector<ObjectGuid> eligible;  // of the group, those who were near
    ObjectGuid turn;                   // only it takes what is not good; empty = anybody
    std::set<ObjectGuid> sparkling;    // who has been told that it may open it
    Faction owner_faction = Faction::none;
    std::vector<ObjectGuid> group;    // owner's group when it died (R27); empty without 15
    std::uint64_t money = 0;
    bool money_taken = false;
    std::vector<LootSlot> slots;
    std::set<ObjectGuid> viewers;     // window open
    std::uint64_t created_ms = 0;
    std::uint64_t expires_ms = 0;
    bool was_rolled = false;          // its corpse stays until the loot expires

    bool empty() const;
    bool rolling() const;
    bool shared() const { return method != LootMethod::LOOT_FREE; }
};

// One entry being rolled for (R20-R25).
struct LootRoll {
    struct Participant {
        ObjectGuid guid;
        bool can_need = false;
        std::optional<LootRollChoice> choice;
        std::uint8_t number = 0;  // rolled when everybody has chosen
    };
    std::uint32_t loot_id = 0;
    std::uint8_t slot = 0;
    std::uint64_t ends_ms = 0;
    std::vector<Participant> participants;
};

// Which loot window a player has open (one at a time, like WoW).
struct LootWindow : Component {
    std::uint32_t loot_id = 0;
};

// grant() leftovers waiting for bag space, saved in character_loot_pending.
struct PendingRewards : Component {
    std::vector<LootItem> items;
    std::uint64_t money = 0;
    std::uint64_t next_try_ms = 0;
    bool empty() const { return items.empty() && money == 0; }
};

class LootService final : public ILoot {
public:
    LootService(World& world, LootConfig config, LootTables tables);

    // --- ILoot ---
    std::vector<LootItem> roll(std::uint32_t loot_table_id, std::uint64_t seed) const override;
    void grant(Player& player, const std::vector<LootItem>& items, std::uint64_t money) override;
    bool is_lootable_by(ObjectGuid corpse, const Player& player) const override;
    std::size_t pending_count(const Player& player) const override;
    bool holds_corpse(ObjectGuid corpse) const override;
    bool can_drop(std::uint32_t loot_table_id, std::uint32_t item_id) const override { return tables_.contains(loot_table_id, item_id); }

    // --- events and ticks ---
    void on_creature_killed(const CreatureKilled& event);
    void on_entered_world(Player& player);
    void on_group_changed(std::uint32_t group_id);
    void update();

    // --- opcodes ---
    void handle_loot(Player& player, ObjectGuid target);
    void handle_take_item(Player& player, std::uint32_t request_id, std::uint32_t loot_id, std::uint8_t slot);
    void handle_take_money(Player& player, std::uint32_t request_id, std::uint32_t loot_id);
    void handle_take_all(Player& player, std::uint32_t loot_id);
    void handle_release(Player& player, std::uint32_t loot_id);
    void handle_roll(Player& player, std::uint32_t roll_id, std::uint8_t choice);
    void handle_master_give(Player& player, std::uint32_t request_id, std::uint32_t loot_id, std::uint8_t slot, ObjectGuid target);

    // Persistence of the pending box (CharacterPart "s12_loot").
    CharacterPart character_part();

    // For tests and for 08/21: the loot of a corpse, or nullptr.
    const CorpseLoot* loot_of(ObjectGuid corpse) const;
    LootTables& tables() { return tables_; }
    const LootConfig& config() const { return config_; }

private:
    CorpseLoot* find_loot(std::uint32_t loot_id);
    bool has_rights(const CorpseLoot& loot, const Player& player) const;
    bool is_dead(const Player& player) const;
    float distance(const CorpseLoot& loot, const Player& player) const;
    // Common checks of the take requests; LOOT_OK when the player may take.
    LootResult check_window(Player& player, std::uint32_t loot_id, CorpseLoot*& out);

    LootResult take_item(Player& player, CorpseLoot& loot, std::uint8_t slot);
    LootResult take_money(Player& player, CorpseLoot& loot);
    void close_window(Player& player, CorpseLoot& loot, bool notify);
    void after_change(CorpseLoot& loot);
    void finish(std::uint32_t loot_id, bool expired);
    // Tells each one, once, that it may open the corpse or no longer may.
    void sync_sparkles(CorpseLoot& loot);
    void send_available(const Player& player, const CorpseLoot& loot, bool lootable);
    void send_to_viewers(const CorpseLoot& loot, const Packet& packet);
    void send_response(Player& player, ObjectGuid target, LootResult result, const CorpseLoot* loot);
    void send_failed(Player& player, std::uint32_t request_id, std::uint32_t loot_id, std::uint8_t slot, LootResult result);

    void deliver_pending(Player& player);
    // Puts what fits in the bags; returns how many are left.
    std::uint32_t store_item(Player& player, std::uint32_t item_id, std::uint32_t count, ObjectGuid source);
    // To the bags; what does not fit, by mail; without mail, to the pending box.
    void hand_over(Player& player, const std::vector<LootItem>& items, std::uint64_t money, ObjectGuid source);
    void mail_leftovers(Player& player, std::vector<LootItem>& items, std::uint64_t& money);

    // --- sharing in a group (loot_sharing.cpp) ---
    void set_up_sharing(CorpseLoot& loot, const CreatureKilled& event);
    ObjectGuid next_turn(std::uint32_t group_id, const std::vector<ObjectGuid>& eligible);
    bool is_near(const CorpseLoot& loot, const Player& player) const;
    bool is_free_for_all(const CorpseLoot& loot) const;
    bool gives(const CorpseLoot& loot, const LootSlot& slot, const Player& player) const;  // as master looter
    bool can_take(const CorpseLoot& loot, const LootSlot& slot, const Player& player) const;
    bool can_see(const CorpseLoot& loot, const LootSlot& slot, const Player& player) const;
    bool can_open(const CorpseLoot& loot, const Player& player) const;
    bool master_is_here(const CorpseLoot& loot) const;
    void start_rolls(CorpseLoot& loot);
    void send_start_roll(Player& player, std::uint32_t roll_id, const LootRoll& roll, LootRoll::Participant& who);
    void send_master_list(Player& player, const CorpseLoot& loot);
    void resolve_roll(std::uint32_t roll_id);
    void deliver_prize(CorpseLoot& loot, std::uint8_t slot);
    void item_gone(CorpseLoot& loot, std::uint8_t slot, ObjectGuid who, const char* mode);
    void end_turn(CorpseLoot& loot);
    void refresh_viewers(const CorpseLoot& loot);
    void update_sharing();
    LootResult split_money(Player& player, CorpseLoot& loot);

    World& world_;
    LootConfig config_;
    LootTables tables_;
    std::uint64_t seed_base_;
    std::uint64_t generated_ = 0;
    std::uint32_t next_loot_id_ = 1;
    std::map<std::uint32_t, CorpseLoot> loots_;
    std::unordered_map<ObjectGuid, std::uint32_t, ObjectGuidHash> loot_by_corpse_;
    std::uint32_t next_roll_id_ = 1;
    std::map<std::uint32_t, LootRoll> rolls_;
    // Per group, the last turn of each member: the next one is the oldest (R19).
    std::map<std::uint32_t, std::map<ObjectGuid, std::uint64_t>> turns_;
    std::uint64_t turn_count_ = 0;
};

}  // namespace tf::loot
