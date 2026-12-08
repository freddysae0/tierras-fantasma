// tf_mockclient: a command-line stand-in for the Godot client, to try a
// locally running authserver + worldserver by hand.
//
//   tf_mockclient register <user> <password>  [--auth http://127.0.0.1:7400]
//   tf_mockclient login    <user> <password>  [--auth ...] [--realm 1]
//
// "login" goes all the way: HTTPS logon, realm list, ticket, ENet connection,
// CMSG_AUTH_SESSION and a ping. It prints each step as one JSON line.
#include "common/opcodes.hpp"
#include "tests/support/mock_client.hpp"

#include <iostream>
#include <string>
#include <vector>

int main(int argc, char** argv) {
    std::vector<std::string> args(argv + 1, argv + argc);
    std::string auth_url = "http://127.0.0.1:7400";
    std::uint32_t realm = 1;
    bool insecure = false;
    std::vector<std::string> positional;
    for (std::size_t i = 0; i < args.size(); ++i) {
        if (args[i] == "--auth" && i + 1 < args.size()) auth_url = args[++i];
        else if (args[i] == "--realm" && i + 1 < args.size()) realm = static_cast<std::uint32_t>(std::stoul(args[++i]));
        else if (args[i] == "--insecure") insecure = true;  // accept self-signed TLS (local only)
        else positional.push_back(args[i]);
    }
    if (positional.size() != 3 || (positional[0] != "register" && positional[0] != "login")) {
        std::cerr << "usage: tf_mockclient register|login <user> <password> [--auth URL] [--realm N] [--insecure]\n";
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
    client.auth_session(realm, ticket->ticket);
    auto reply = client.wait_for(tf::Opcode::SMSG_AUTH_RESPONSE);
    if (!reply) {
        step("auth_session", {{"result", "no answer"}});
        return 1;
    }
    tf::ByteBuffer payload(std::span(reply->payload.data()));
    const auto result = payload.read_u8().value_or(0xFF);
    step("auth_session", {{"result", result}, {"account_id", payload.read_u32().value_or(0)}});
    if (result != 0) return 1;

    client.send(tf::Opcode::CMSG_PING, [](tf::ByteBuffer& b) { b.write_u32(1); });
    step("ping", {{"pong", client.wait_for(tf::Opcode::SMSG_PONG).has_value()}});
    client.disconnect();
    return 0;
}
