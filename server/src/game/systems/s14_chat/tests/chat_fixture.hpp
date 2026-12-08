// Test helpers of system 14: fakes of the systems the chat calls (01, 15, 17,
// 19) and a reader of the chat packets.
#pragma once

#include "common/db/database.hpp"
#include "game/core/contracts/s01_accounts.hpp"
#include "game/core/contracts/s15_social.hpp"
#include "game/core/contracts/s17_zones.hpp"
#include "game/core/contracts/s14_chat.hpp"
#include "game/core/contracts/s19_moderation.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s14_chat/chat.hpp"
#include "game/systems/s14_chat/chat_text.hpp"
#include "tests/support/test_world.hpp"

#include <algorithm>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace tf::s14::test {

struct FakeAccounts final : IAccounts {
    std::map<std::uint32_t, std::int64_t> muted;  // account -> unix seconds
    std::set<std::uint32_t> protected_accounts;
    std::map<std::uint32_t, std::uint8_t> levels;

    std::uint8_t access_level(std::uint32_t id) const override {
        auto it = levels.find(id);
        return it == levels.end() ? 0 : it->second;
    }
    bool has_permission(std::uint32_t, std::string_view) const override { return false; }
    bool is_muted(std::uint32_t id) const override { return muted_until(id) > db::unix_now(); }
    std::int64_t muted_until(std::uint32_t id) const override {
        auto it = muted.find(id);
        return it == muted.end() ? 0 : it->second;
    }
    bool is_protected(std::uint32_t id) const override { return protected_accounts.contains(id); }
    void sanction(const SanctionRequest&, SanctionCallback done) override { done(SanctionResult::ok); }
    void lift_sanctions(std::uint32_t, std::uint32_t, SanctionCallback done) override { done(SanctionResult::ok); }
    void set_access_level(std::uint32_t, std::uint32_t, std::int32_t, std::uint8_t, SanctionCallback done) override {
        done(SanctionResult::ok);
    }
    void kick_account(std::uint32_t, SessionCloseReason) override {}
    void log_gm_action(std::uint32_t, std::string_view, std::uint32_t, std::uint64_t, bool, std::string_view) override {}
};

struct FakeSocial final : ISocial {
    std::map<std::uint64_t, std::uint32_t> group_of, guild_of;  // player guid -> id
    std::set<std::pair<std::uint64_t, std::uint64_t>> ignoring;  // (who, ignored)
    std::set<std::pair<std::uint64_t, std::uint64_t>> friends;   // (a, has b as friend)

    std::uint32_t group_id(const Player& p) const override {
        auto it = group_of.find(p.guid().raw);
        return it == group_of.end() ? 0 : it->second;
    }
    std::vector<ObjectGuid> group_members(std::uint32_t id) const override { return members(group_of, id); }
    std::uint32_t guild_id(const Player& p) const override {
        auto it = guild_of.find(p.guid().raw);
        return it == guild_of.end() ? 0 : it->second;
    }
    std::vector<ObjectGuid> guild_members(std::uint32_t id) const override { return members(guild_of, id); }
    bool is_ignoring(const Player& who, const Player& sender) const override {
        return ignoring.contains({who.guid().raw, sender.guid().raw});
    }
    bool are_friends(const Player& a, const Player& b) const override { return friends.contains({a.guid().raw, b.guid().raw}); }

private:
    static std::vector<ObjectGuid> members(const std::map<std::uint64_t, std::uint32_t>& of, std::uint32_t id) {
        std::vector<ObjectGuid> out;
        for (const auto& [guid, value] : of) {
            if (value == id) out.push_back({guid});
        }
        return out;
    }
};

// Zones by x: [0, 100) zone 1 (contested), [100, 200) zone 2 = capital of the Seal,
// [200, 300) zone 3 = capital of the Seal too, [300, ...) zone 4 = capital of the Veil.
struct FakeZones final : IZones {
    std::vector<ZoneInfo> zones;
    FakeZones() {
        zones.push_back({1, "Frontera", 1, 10, Faction::none, false, false, false});
        zones.push_back({2, "Capital A", 1, 60, Faction::seal, true, true, true});
        zones.push_back({3, "Capital B", 1, 60, Faction::seal, true, true, true});
        zones.push_back({4, "Capital del Velo", 1, 60, Faction::veil, true, true, true});
    }
    const ZoneInfo* zone_at(const Position& p) const override {
        const auto index = std::min<std::size_t>(static_cast<std::size_t>(p.x / 100.0f), 3);
        return &zones[index];
    }
    bool is_rest_area(const Position& p) const override { return zone_at(p)->rest_area; }
    bool pvp_allowed(const Player&, const Player&) const override { return true; }
    bool teleport(Player& player, const Position& to) override {
        player.position = to;
        return true;
    }
};

struct FakeCommands final : ICommands {
    std::vector<std::pair<std::string, std::uint8_t>> executed;  // line, access level
    void register_command(std::string, std::string, std::uint8_t, std::string, CommandHandler) override {}
    bool execute(std::string_view line, CommandContext& context, std::string& output) override {
        if (line.rfind(".help", 0) != 0) return false;  // only ".help" is a command here
        executed.emplace_back(std::string(line), context.access_level);
        output = "Comandos: .help";
        return true;
    }
    bool has_permission(std::uint8_t, std::string_view) const override { return true; }
};

struct ChatLine {
    std::uint64_t message_id = 0;
    ChatMsgType type{};
    std::uint32_t channel_id = 0;
    std::uint64_t sender_guid = 0;
    std::string sender_name;
    std::uint8_t flags = 0;
    bool garbled = false;
    std::string text;
};

inline ChatLine read_chat(const Packet& packet) {
    ByteBuffer b(std::span(packet.payload.data()));
    ChatLine line;
    line.message_id = b.read_u64().value_or(0);
    line.type = static_cast<ChatMsgType>(b.read_u8().value_or(0xFF));
    line.channel_id = b.read_u32().value_or(0);
    line.sender_guid = b.read_u64().value_or(0);
    line.sender_name = b.read_string().value_or("");
    line.flags = b.read_u8().value_or(0);
    line.garbled = b.read_u8().value_or(0) != 0;
    line.text = b.read_string().value_or("");
    return line;
}

struct Restricted {
    ChatRestriction reason{};
    std::uint32_t seconds_left = 0;
};

inline Restricted read_restricted(const Packet& packet) {
    ByteBuffer b(std::span(packet.payload.data()));
    return {static_cast<ChatRestriction>(b.read_u8().value_or(0xFF)), b.read_u32().value_or(0)};
}

inline void send_chat(tf::test::FakeClient& client, ChatMsgType type, const std::string& text,
                      const std::string& target = "", std::uint32_t channel = 0) {
    client.send(Opcode::CMSG_MESSAGECHAT, [&](ByteBuffer& b) {
        b.write_u8(static_cast<std::uint8_t>(type));
        b.write_string(target);
        b.write_u32(channel);
        b.write_string(text);
    });
}

inline Position at(float x, float y = 0.0f, std::uint32_t map = 0) {
    Position p;
    p.map_id = map;
    p.x = x;
    p.y = y;
    return p;
}

}  // namespace tf::s14::test
