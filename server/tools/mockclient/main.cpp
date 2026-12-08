// tf_mockclient: a command-line stand-in for the Godot client, to try a
// locally running authserver + worldserver by hand.
//
//   tf_mockclient register <user> <password>  [--auth http://127.0.0.1:7400]
//   tf_mockclient login    <user> <password>  [--auth ...] [--realm 1]
//   tf_mockclient play     <user> <password>  [--auth ...] [--character Nombre]
//
// "login" goes all the way: HTTPS logon, realm list, ticket, ENet connection,
// CMSG_AUTH_SESSION and a ping. "play" goes on into the game: character list,
// create (if missing), enter the world, load the chunks, walk east, say
// something and log out. It prints each step as one JSON line.
#include "common/opcodes.hpp"
#include "tests/support/mock_client.hpp"

#include <chrono>
#include <functional>
#include <iostream>
#include <string>
#include <thread>
#include <vector>

namespace {

using tf::ByteBuffer;
using tf::Opcode;

ByteBuffer payload_of(const tf::Packet& packet) { return ByteBuffer(std::span(packet.payload.data())); }

// The rest of "play": runs after CMSG_AUTH_SESSION answered AUTH_OK.
int play(tf::test::MockClient& client, const std::string& character_name,
         const std::function<void(const char*, const nlohmann::json&)>& step) {
    using namespace std::chrono_literals;
    std::this_thread::sleep_for(2100ms);  // 02 R1: no character list right after authenticating
    client.send(Opcode::CMSG_CHAR_ENUM);
    auto list = client.wait_for(Opcode::SMSG_CHAR_ENUM);
    if (!list) return step("char_enum", {{"result", "no answer"}}), 1;
    std::uint64_t guid = 0;
    {
        auto b = payload_of(*list);
        const auto count = b.read_u8().value_or(0);
        for (std::uint8_t i = 0; i < count; ++i) {
            const auto g = b.read_u64().value_or(0);
            const auto name = b.read_string().value_or("");
            b.read_u8();   // race_id
            b.read_u8();   // class_id
            b.read_u8();   // level
            b.read_u16();  // zone_id
            for (int k = 0; k < 6; ++k) b.read_u8();  // appearance
            if (name == character_name) guid = g;
            b.read_u32();  // at_login
            b.read_u8();
            b.read_u64();
        }
        step("char_enum", {{"characters", count}});
    }
    if (guid == 0) {
        client.send(Opcode::CMSG_CHAR_CREATE, [&](ByteBuffer& b) {
            b.write_string(character_name);
            b.write_u8(1);  // human
            b.write_u8(1);  // warrior
            for (int i = 0; i < 6; ++i) b.write_u8(0);  // appearance
        });
        auto created = client.wait_for(Opcode::SMSG_CHAR_CREATE);
        if (!created) return step("char_create", {{"result", "no answer"}}), 1;
        auto b = payload_of(*created);
        const auto result = b.read_u8().value_or(0xFF);
        guid = b.read_u64().value_or(0);
        step("char_create", {{"result", result}, {"guid", guid}});
        if (result != 0) return 1;
    }

    client.send(Opcode::CMSG_PLAYER_LOGIN, [&](ByteBuffer& b) { b.write_u64(guid); });
    auto verify = client.wait_for(Opcode::SMSG_LOGIN_VERIFY_WORLD, {}, 5000ms);
    if (!verify) return step("enter_world", {{"result", "no answer"}}), 1;
    float x = 0, y = 0;
    {
        auto b = payload_of(*verify);
        const auto map = b.read_u16().value_or(0);
        x = b.read_f32().value_or(0);
        y = b.read_f32().value_or(0);
        step("enter_world", {{"map", map}, {"x", x}, {"y", y}});
    }
    step("self_object_create", {{"received", client.wait_for(Opcode::SMSG_OBJECT_CREATE).has_value()}});

    if (auto available = client.wait_for(Opcode::SMSG_CHUNK_AVAILABLE)) {
        auto b = payload_of(*available);
        const auto map = b.read_u16().value_or(0);
        const auto count = b.read_u8().value_or(0);
        std::vector<std::pair<std::int32_t, std::int32_t>> chunks;
        for (std::uint8_t i = 0; i < count; ++i) {
            const auto cx = b.read_i32().value_or(0);
            const auto cy = b.read_i32().value_or(0);
            b.read_u32();
            chunks.emplace_back(cx, cy);
        }
        client.send(Opcode::CMSG_CHUNK_REQUEST, [&](ByteBuffer& out) {
            out.write_u16(map);
            out.write_u8(static_cast<std::uint8_t>(chunks.size()));
            for (auto [cx, cy] : chunks) {
                out.write_i32(cx);
                out.write_i32(cy);
            }
        });
        int received = 0;
        for (std::size_t i = 0; i < chunks.size(); ++i) {
            if (client.wait_for(Opcode::SMSG_CHUNK_DATA)) ++received;
        }
        step("chunks", {{"available", count}, {"received", received}});
    }

    // Walk east for 2 seconds (one input every 50 ms, like the client), then stop.
    std::uint32_t sequence = 0;
    for (int i = 0; i < 40; ++i) {
        client.send(Opcode::CMSG_MOVE_INPUT, [&](ByteBuffer& b) {
            b.write_u32(++sequence);
            b.write_u8(3);  // east
        }, tf::net::Channel::unreliable);
        std::this_thread::sleep_for(50ms);
    }
    client.send(Opcode::CMSG_MOVE_INPUT, [&](ByteBuffer& b) {
        b.write_u32(++sequence);
        b.write_u8(0);
    }, tf::net::Channel::unreliable);
    std::this_thread::sleep_for(300ms);
    float last_x = x, last_y = y;
    while (auto ack = client.wait_for(Opcode::SMSG_MOVE_ACK, {}, 200ms)) {
        auto b = payload_of(*ack);
        b.read_u32();
        last_x = b.read_f32().value_or(last_x);
        last_y = b.read_f32().value_or(last_y);
    }
    step("walk", {{"from_x", x}, {"to_x", last_x}, {"to_y", last_y}, {"inputs", sequence}});

    client.send(Opcode::CMSG_MESSAGECHAT, [](ByteBuffer& b) {
        b.write_u8(0);  // CHAT_MSG_SAY
        b.write_string("");
        b.write_u32(0);
        b.write_string("Buenas, viajeros");
    });
    step("say", {{"echo", client.wait_for(Opcode::SMSG_MESSAGECHAT).has_value()}});

    for (Opcode op : {Opcode::SMSG_XP_STATE, Opcode::SMSG_INVENTORY_FULL, Opcode::SMSG_UNIT_HEALTH}) {
        step(tf::opcode_name(op), {{"received", client.wait_for(op, {}, 500ms).has_value()}});
    }

    client.send(Opcode::CMSG_LOGOUT_REQUEST);
    auto logout = client.wait_for(Opcode::SMSG_LOGOUT_RESPONSE);
    if (logout) {
        auto b = payload_of(*logout);
        const auto result = b.read_u8().value_or(0xFF);
        const auto instant = b.read_u8().value_or(0);
        step("logout", {{"result", result}, {"instant", instant}, {"wait_seconds", b.read_u8().value_or(0)}});
    }
    return 0;
}

}  // namespace

int main(int argc, char** argv) {
    std::vector<std::string> args(argv + 1, argv + argc);
    std::string auth_url = "http://127.0.0.1:7400";
    std::uint32_t realm = 1;
    bool insecure = false;
    std::string character = "Aldara";
    std::vector<std::string> positional;
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (args[i] == "--auth" && i + 1 < args.size()) auth_url = args[++i];
        else if (args[i] == "--realm" && i + 1 < args.size()) realm = static_cast<std::uint32_t>(std::stoul(args[++i]));
        else if (args[i] == "--insecure") insecure = true;  // accept self-signed TLS (local only)
        else if (args[i] == "--character" && i + 1 < args.size()) character = args[++i];
        else positional.push_back(args[i]);
    }
    if (positional.size() != 3 || (positional[0] != "register" && positional[0] != "login" && positional[0] != "play")) {
        std::cerr << "usage: tf_mockclient register|login|play <user> <password> [--auth URL] [--realm N] [--character Nombre] [--insecure]\n";
        return 2;
    }

    tf::test::MockClient client(auth_url, !insecure);
    auto step = [](const char* name, const nlohmann::json& data) {
        std::cout << nlohmann::json{{"step", name}, {"data", data}}.dump() << "\n";
    };

    if (positional[0] == "register") {
        auto reply = client.register_account(positional[1], positional[2]);
        step("register", reply);
        return reply.value("result", "") == "REGISTER_OK" ? 0 : 1;
    }

    auto logon = client.logon(positional[1], positional[2]);
    step("logon", logon);
    if (logon.value("result", "") != "LOGON_OK") return 1;
    step("realms", client.realms());
    auto ticket = client.request_ticket(realm);
    if (!ticket) {
        step("ticket", {{"result", "failed"}});
        return 1;
    }
    step("ticket", {{"address", ticket->address}, {"port", ticket->port}});
    if (!client.connect_world(ticket->address, ticket->port)) {
        step("connect", {{"result", "timeout"}});
        return 1;
    }
    client.auth_session(ticket->ticket);
    auto reply = client.wait_for(tf::Opcode::SMSG_AUTH_RESPONSE);
    if (!reply) {
        step("auth_session", {{"result", "no answer"}});
        return 1;
    }
    tf::ByteBuffer payload(std::span(reply->payload.data()));
    const auto result = payload.read_u8().value_or(0xFF);
    step("auth_session", {{"result", result}, {"access_level", payload.read_u8().value_or(0)}});
    if (result != 0) return 1;

    client.send(tf::Opcode::CMSG_PING, [](tf::ByteBuffer& b) { b.write_u32(1); });
    step("ping", {{"pong", client.wait_for(tf::Opcode::SMSG_PONG).has_value()}});
    int code = 0;
    if (positional[0] == "play") code = play(client, character, step);
    client.disconnect();
    return code;
}
