#include "tests/support/test_world.hpp"

#include "common/crypto.hpp"
#include "common/db/migrations.hpp"
#include "game/core/core_handlers.hpp"
#include "game/systems_registry.hpp"

#include <algorithm>
#include <stdexcept>

namespace tf::test {

namespace {

std::unique_ptr<db::DbWorker> memory_db(const std::string& name) {
    auto db = db::Database::open(":memory:");
    const auto result = db::apply_migrations(*db, std::filesystem::path(TF_SQL_DIR) / name);
    if (!result.ok()) throw std::runtime_error(result.error);
    return std::make_unique<db::DbWorker>(std::move(db), db::DbWorker::Mode::synchronous);
}

}  // namespace

// ---------------------------------------------------------- FakeClient ---

Session& FakeClient::session() {
    Session* s = world_->world().find_session(session_id_);
    if (!s) throw std::runtime_error("FakeClient: session is gone");
    return *s;
}

void FakeClient::send(Opcode opcode, const std::function<void(ByteBuffer&)>& write) {
    Packet packet{opcode, {}};
    if (write) write(packet.payload);
    send(std::move(packet));
}

void FakeClient::send(Packet packet) { session().queue(std::move(packet)); }

void FakeClient::collect() {
    if (Session* s = world_->world().find_session(session_id_)) {
        for (auto& packet : s->take_outbox()) received_.push_back(std::move(packet));
    }
}

std::vector<Packet> FakeClient::take_received() {
    collect();
    return std::exchange(received_, {});
}

std::optional<Packet> FakeClient::expect(Opcode opcode) {
    collect();
    auto it = std::find_if(received_.begin(), received_.end(), [&](const Packet& p) { return p.opcode == opcode; });
    if (it == received_.end()) return std::nullopt;
    Packet packet = std::move(*it);
    received_.erase(it);
    return packet;
}

std::size_t FakeClient::count(Opcode opcode) {
    collect();
    return static_cast<std::size_t>(
        std::count_if(received_.begin(), received_.end(), [&](const Packet& p) { return p.opcode == opcode; }));
}

// ----------------------------------------------------------- TestWorld ---

TestWorld::TestWorld(std::vector<std::string> systems, std::string config_text) {
    config_.parse("Log.Level = error\n" + config_text);
    auth_ = memory_db("auth");
    characters_ = memory_db("characters");
    auth_->startup_connection().exec(
        "INSERT INTO realmlist (id, name, address, port, online) VALUES (1, 'Pruebas', '127.0.0.1', 7401, 1)");
    content_ = std::make_unique<ContentStore>(config_.get_string("World.DataDir", TF_DATA_DIR));

    WorldSettings settings;
    world_ = std::make_unique<World>(settings, WorldDeps{&config_, auth_.get(), characters_.get(), content_.get(), nullptr});

    auto all = make_all_systems();
    std::vector<std::unique_ptr<System>> chosen;
    const bool everything = systems.size() == 1 && systems[0] == "*";
    for (auto& system : all) {
        if (everything || std::find(systems.begin(), systems.end(), std::string(system->name())) != systems.end()) {
            chosen.push_back(std::move(system));
        }
    }
    if (!everything && chosen.size() != systems.size()) throw std::runtime_error("TestWorld: unknown system name");
    installed_ok_ = world_->install_systems(std::move(chosen));
}

TestWorld::~TestWorld() = default;

FakeClient TestWorld::connect() { return FakeClient(*this, world_->add_session().id()); }

Player& TestWorld::spawn_player(FakeClient& client, const PlayerSpec& spec) {
    auto& db = characters_->startup_connection();
    db.prepare(
          "INSERT INTO characters (account_id, name, race_id, class_id, level, map_id, position_x, position_y, created_at)"
          " VALUES (?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9)")
        .bind(1, spec.account_id)
        .bind(2, spec.name)
        .bind(3, static_cast<int>(spec.race_id))
        .bind(4, static_cast<int>(spec.class_id))
        .bind(5, static_cast<int>(spec.level))
        .bind(6, spec.position.map_id)
        .bind(7, static_cast<double>(spec.position.x))
        .bind(8, static_cast<double>(spec.position.y))
        .bind(9, db::unix_now())
        .run();
    const auto guid = ObjectGuid::make(GuidType::player, static_cast<std::uint64_t>(db.last_insert_id()));

    auto player = std::make_unique<Player>(guid);
    player->session_id = client.session().id();
    player->account_id = spec.account_id;
    player->name = spec.name;
    player->race_id = spec.race_id;
    player->class_id = spec.class_id;
    player->level = spec.level;
    player->faction = spec.faction;
    player->position = spec.position;
    Player& ref = world_->add_player(std::move(player));

    client.session().set_account_id(spec.account_id);
    client.session().set_player_guid(guid.raw);
    client.session().set_state(SessionState::in_world);
    return ref;
}

std::string TestWorld::make_ticket(const std::string& username) {
    auto& db = auth_->startup_connection();
    db.prepare("INSERT OR IGNORE INTO account (username, password_hash, created_at) VALUES (?1, 'x', ?2)")
        .bind(1, username)
        .bind(2, db::unix_now())
        .run();
    auto id = db.prepare("SELECT id FROM account WHERE username = ?1");
    id.bind(1, username);
    id.step();
    const std::string ticket = crypto::to_hex(crypto::random_bytes(32));
    db.prepare(
          "INSERT INTO realm_ticket (ticket_hash, account_id, realm_id, created_at, expires_at)"
          " VALUES (?1, ?2, 1, ?3, ?4)")
        .bind(1, ticket_hash(ticket))
        .bind(2, id.column_int(0))
        .bind(3, db::unix_now())
        .bind(4, db::unix_now() + 60)
        .run();
    return ticket;
}

void TestWorld::tick(std::chrono::milliseconds elapsed) { world_->update(elapsed); }

void TestWorld::advance(std::chrono::milliseconds total, std::chrono::milliseconds step) {
    for (std::chrono::milliseconds done{0}; done < total; done += step) tick(step);
}

}  // namespace tf::test
