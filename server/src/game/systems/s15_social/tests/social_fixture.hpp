// Shared setup for the s15 tests: a TestWorld with s15_social, a fake IMoney
// and helpers to bring characters in and out of the world (what 02 does).
#pragma once

#include "common/byte_buffer.hpp"
#include "common/packet.hpp"
#include "game/core/contracts/s11_money.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s15_social/social.hpp"
#include "game/world.hpp"
#include "tests/support/test_world.hpp"

#include <deque>
#include <map>
#include <memory>
#include <string>

namespace tf::s15::test {

class FakeMoney final : public IMoney {
public:
    std::uint64_t money(const Player& player) const override {
        auto it = wallet.find(player.guid());
        return it == wallet.end() ? 0 : it->second;
    }
    bool modify_money(Player& player, std::int64_t delta, MoneyReason) override {
        auto& value = wallet[player.guid()];
        if (delta < 0 && static_cast<std::uint64_t>(-delta) > value) return false;
        value = static_cast<std::uint64_t>(static_cast<std::int64_t>(value) + delta);
        return true;
    }
    std::map<ObjectGuid, std::uint64_t> wallet;
};

struct SocialResultPacket {
    SocialCommand command{};
    SocialResult result{};
    std::string name;
};

struct FriendStatusPacket {
    FriendStatus status{};
    ObjectGuid guid;
    std::string name;
    bool mutual = false;
    bool online = false;
    std::uint8_t level = 0;
};

// One connected character.
struct Character {
    tf::test::FakeClient client;
    Player* player = nullptr;

    Player& operator*() { return *player; }
    Player* operator->() { return player; }
};

struct SocialWorld {
    explicit SocialWorld(std::string config = "", bool with_money = true) : tw({"s15_social"}, std::move(config)) {
        if (with_money) {
            money = std::make_shared<FakeMoney>();
            tw.world().services().provide<IMoney>(money);
        }
    }

    Social& social() { return *dynamic_cast<Social*>(tw.world().services().get<ISocial>()); }

    // Spawns and "enters the world" (PlayerEnteredWorld, as 02 publishes it).
    Character join(const std::string& name, Faction faction = Faction::seal, std::uint32_t account = 0, std::uint8_t level = 20) {
        auto client = tw.connect();
        Player& player = tw.spawn_player(client, {.name = name, .level = level, .faction = faction,
                                                  .account_id = account ? account : next_account++});
        // The harness does not fill the faction column that 02 adds.
        tw.characters_db().prepare("UPDATE characters SET faction = ?1 WHERE guid = ?2")
            .bind(1, static_cast<int>(faction))
            .bind(2, static_cast<std::int64_t>(player.guid().counter()))
            .run();
        tw.world().events().publish(PlayerEnteredWorld{player.guid(), false});
        return Character{client, &player};
    }

    // Leaves the world like 02: event, save, removal.
    void leave(Character& character) {
        const auto guid = character.player->guid();
        tw.world().events().publish(PlayerLeavingWorld{guid});
        tw.world().characters().save(*character.player);
        tw.world().remove_player(guid);
        character.player = nullptr;
    }

    tf::test::TestWorld tw;
    std::shared_ptr<FakeMoney> money;
    std::uint32_t next_account = 100;
};

inline void write_string(ByteBuffer& b, const std::string& s) { b.write_string(s); }

// Sends an opcode and runs one tick; clears what the client had received before.
inline void send(SocialWorld& sw, Character& c, Opcode opcode, const std::function<void(ByteBuffer&)>& write = {}) {
    c.client.take_received();
    c.client.send(opcode, write);
    sw.tw.tick();
}

inline void send_name(SocialWorld& sw, Character& c, Opcode opcode, const std::string& name) {
    send(sw, c, opcode, [&](ByteBuffer& b) { b.write_string(name); });
}

inline void send_guid(SocialWorld& sw, Character& c, Opcode opcode, ObjectGuid guid) {
    send(sw, c, opcode, [&](ByteBuffer& b) { b.write_u64(guid.raw); });
}

inline void add_friend(SocialWorld& sw, Character& c, const std::string& name, const std::string& note = "") {
    send(sw, c, Opcode::CMSG_ADD_FRIEND, [&](ByteBuffer& b) {
        b.write_string(name);
        b.write_string(note);
    });
}

inline std::optional<SocialResultPacket> take_result(Character& c) {
    auto packet = c.client.expect(Opcode::SMSG_SOCIAL_RESULT);
    if (!packet) return std::nullopt;
    ByteBuffer b(std::span(packet->payload.data()));
    SocialResultPacket out;
    out.command = static_cast<SocialCommand>(b.read_u8().value_or(0xFF));
    out.result = static_cast<SocialResult>(b.read_u8().value_or(0xFF));
    out.name = b.read_string().value_or("");
    return out;
}

// The result of the last command (SOCIAL_INVALID with command 0xFF if none).
inline SocialResult result(Character& c) {
    auto r = take_result(c);
    return r ? r->result : static_cast<SocialResult>(0xFF);
}

inline std::optional<FriendStatusPacket> take_friend_status(Character& c) {
    auto packet = c.client.expect(Opcode::SMSG_FRIEND_STATUS);
    if (!packet) return std::nullopt;
    ByteBuffer b(std::span(packet->payload.data()));
    FriendStatusPacket out;
    out.status = static_cast<FriendStatus>(b.read_u8().value_or(0xFF));
    out.guid = ObjectGuid{b.read_u64().value_or(0)};
    out.name = b.read_string().value_or("");
    out.mutual = b.read_u8().value_or(0) != 0;
    out.online = b.read_u8().value_or(0) != 0;
    out.level = b.read_u8().value_or(0);
    return out;
}

}  // namespace tf::s15::test
