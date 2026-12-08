// In-process test harness: a World without network, with in-memory databases
// (migrations applied) and synchronous DB workers, so tests are fast and
// deterministic. This is "mocking the client" at the session level: a
// FakeClient pushes packets into a Session and reads what the server answers.
//
//     tf::test::TestWorld tw;                         // core only
//     tf::test::TestWorld tw({"s10_inventory"});      // core + some systems
//     auto client = tw.connect();                     // unauthenticated session
//     auto& player = tw.spawn_player(client, {.name = "Aldara"});  // in_world
//     client.send(tf::Opcode::CMSG_PING, [](tf::ByteBuffer& b) { b.write_u32(7); });
//     tw.tick();
//     auto pong = client.expect(tf::Opcode::SMSG_PONG);
//
// For a test over real ENet + HTTPS, see mock_client.hpp.
#pragma once

#include "common/config.hpp"
#include "common/db/db_worker.hpp"
#include "game/core/content.hpp"
#include "game/world.hpp"

#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <vector>

namespace tf::test {

class TestWorld;

class FakeClient {
public:
    FakeClient(TestWorld& world, std::uint64_t session_id) : world_(&world), session_id_(session_id) {}

    Session& session();
    void send(Opcode opcode, const std::function<void(ByteBuffer&)>& write = {});
    void send(Packet packet);

    // Everything the server sent since the last call (and clears it).
    std::vector<Packet> take_received();
    // The first packet with this opcode received so far (removes it), or nullopt.
    std::optional<Packet> expect(Opcode opcode);
    std::size_t count(Opcode opcode);

private:
    void collect();
    TestWorld* world_;
    std::uint64_t session_id_;
    std::vector<Packet> received_;
};

struct PlayerSpec {
    std::string name = "Tester";
    std::uint8_t race_id = 1;
    std::uint8_t class_id = 1;
    std::uint8_t level = 1;
    Faction faction = Faction::seal;
    Position position{};
    std::uint32_t account_id = 1;
};

class TestWorld {
public:
    // systems: folder names to install (e.g. "s10_inventory"); empty = none;
    // {"*"} = all. Config lines (Key = value) override the defaults.
    explicit TestWorld(std::vector<std::string> systems = {}, std::string config_text = "");
    ~TestWorld();

    World& world() { return *world_; }
    Config& config() { return config_; }
    db::Database& auth_db() { return auth_->startup_connection(); }
    db::Database& characters_db() { return characters_->startup_connection(); }

    FakeClient connect();
    // Creates a character row and a Player in the world bound to the client's
    // session (state in_world), without going through 02's login flow.
    Player& spawn_player(FakeClient& client, const PlayerSpec& spec = {});
    // Creates an account + a valid realm ticket; returns the ticket (hex).
    std::string make_ticket(const std::string& username = "tester");

    void tick(std::chrono::milliseconds elapsed = std::chrono::milliseconds(50));
    void advance(std::chrono::milliseconds total, std::chrono::milliseconds step = std::chrono::milliseconds(50));

    bool installed_ok() const { return installed_ok_; }

private:
    Config config_;
    std::unique_ptr<db::DbWorker> auth_;
    std::unique_ptr<db::DbWorker> characters_;
    std::unique_ptr<ContentStore> content_;
    std::unique_ptr<World> world_;
    bool installed_ok_ = true;
};

}  // namespace tf::test
