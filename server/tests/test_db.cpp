#include "common/db/database.hpp"
#include "common/db/db_worker.hpp"
#include "common/db/migrations.hpp"
#include "game/core/character_store.hpp"
#include "tests/tf_test.hpp"

#include <filesystem>
#include <fstream>

using namespace tf;

namespace {

std::filesystem::path temp_folder(const char* name) {
    auto dir = std::filesystem::temp_directory_path() / "tf_tests" / name;
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    return dir;
}

void write_file(const std::filesystem::path& path, const std::string& text) {
    std::ofstream(path, std::ios::binary) << text;
}

}  // namespace

TF_TEST(db_bind_step_and_columns) {
    auto db = db::Database::open(":memory:");
    db->exec("CREATE TABLE t (id INTEGER PRIMARY KEY, name TEXT, score REAL, data BLOB)");
    const std::vector<std::uint8_t> blob{1, 2, 3};
    db->prepare("INSERT INTO t (name, score, data) VALUES (?1, ?2, ?3)").bind(1, "Aldara").bind(2, 1.5).bind_blob(3, blob).run();
    TF_CHECK_EQ(db->last_insert_id(), 1);
    auto stmt = db->prepare("SELECT name, score, data FROM t WHERE id = ?1");
    stmt.bind(1, 1);
    TF_CHECK(stmt.step());
    TF_CHECK_EQ(stmt.column_text(0), std::string("Aldara"));
    TF_CHECK_EQ(stmt.column_double(1), 1.5);
    TF_CHECK(stmt.column_blob(2) == blob);
    TF_CHECK(!stmt.step());
}

TF_TEST(db_transaction_rolls_back_unless_committed) {
    auto db = db::Database::open(":memory:");
    db->exec("CREATE TABLE t (v INTEGER)");
    {
        db::Transaction tx(*db);
        db->exec("INSERT INTO t VALUES (1)");
    }
    auto count = db->prepare("SELECT COUNT(*) FROM t");
    count.step();
    TF_CHECK_EQ(count.column_int(0), 0);
}

TF_TEST(db_migrations_apply_once_in_order_and_detect_changes) {
    const auto dir = temp_folder("migrations");
    write_file(dir / "00_001_core.sql", "CREATE TABLE a (id INTEGER);");
    write_file(dir / "05_001_combat.sql", "CREATE TABLE b (a_id INTEGER);");
    auto db = db::Database::open(":memory:");

    auto first = db::apply_migrations(*db, dir);
    TF_CHECK(first.ok());
    TF_CHECK_EQ(first.applied.size(), 2u);
    TF_CHECK_EQ(first.applied[0], std::string("00_001_core.sql"));

    auto second = db::apply_migrations(*db, dir);
    TF_CHECK(second.ok());
    TF_CHECK_EQ(second.applied.size(), 0u);

    write_file(dir / "00_001_core.sql", "CREATE TABLE a (id INTEGER, extra TEXT);");
    auto changed = db::apply_migrations(*db, dir);
    TF_CHECK(!changed.ok());
}

TF_TEST(db_failed_migration_leaves_nothing_behind) {
    const auto dir = temp_folder("migrations_bad");
    write_file(dir / "00_001_bad.sql", "CREATE TABLE ok (id INTEGER); THIS IS NOT SQL;");
    auto db = db::Database::open(":memory:");
    auto result = db::apply_migrations(*db, dir);
    TF_CHECK(!result.ok());
    auto stmt = db->prepare("SELECT COUNT(*) FROM sqlite_master WHERE name = 'ok'");
    stmt.step();
    TF_CHECK_EQ(stmt.column_int(0), 0);
}

TF_TEST(db_core_migrations_of_the_repository_apply) {
    for (const char* name : {"auth", "characters"}) {
        auto db = db::Database::open(":memory:");
        auto result = db::apply_migrations(*db, std::filesystem::path(TF_SQL_DIR) / name);
        TF_CHECK(result.ok());
        if (!result.ok()) std::cerr << result.error << "\n";
    }
}

TF_TEST(db_threaded_worker_runs_callbacks_on_caller_thread) {
    const auto dir = temp_folder("worker");
    auto db = db::Database::open((dir / "w.db").string());
    db->exec("CREATE TABLE t (v INTEGER)");
    db::DbWorker worker(std::move(db), db::DbWorker::Mode::threaded);
    int seen = -1;
    auto value = std::make_shared<std::int64_t>(0);
    worker.post([](db::Database& d) { d.exec("INSERT INTO t VALUES (42)"); });
    worker.post(
        [value](db::Database& d) {
            auto s = d.prepare("SELECT v FROM t");
            s.step();
            *value = s.column_int(0);
        },
        [&] { seen = static_cast<int>(*value); });
    worker.drain();
    TF_CHECK_EQ(seen, -1);  // not yet: callbacks wait for process_callbacks()
    worker.process_callbacks();
    TF_CHECK_EQ(seen, 42);
}

namespace {
struct Gold : Component {
    std::int64_t amount = 0;
};
}  // namespace

TF_TEST(character_store_loads_and_saves_parts_in_one_transaction) {
    auto db = db::Database::open(":memory:");
    db->exec("CREATE TABLE character_gold (guid INTEGER PRIMARY KEY, amount INTEGER NOT NULL)");
    db->exec("INSERT INTO character_gold VALUES (7, 150)");
    db::DbWorker worker(std::move(db), db::DbWorker::Mode::synchronous);
    CharacterStore store(&worker);
    store.add_part({"gold",
                    [](db::Database& d, ObjectGuid guid) -> CharacterPart::Apply {
                        auto s = d.prepare("SELECT amount FROM character_gold WHERE guid = ?1");
                        s.bind(1, static_cast<std::int64_t>(guid.counter()));
                        const std::int64_t amount = s.step() ? s.column_int(0) : 0;
                        return [amount](Player& p) { p.get_or_add<Gold>().amount = amount; };
                    },
                    [](const Player& p) -> CharacterPart::Write {
                        const auto amount = p.get<Gold>() ? p.get<Gold>()->amount : 0;
                        const auto guid = static_cast<std::int64_t>(p.guid().counter());
                        return [amount, guid](db::Database& d) {
                            d.prepare("INSERT OR REPLACE INTO character_gold VALUES (?1, ?2)").bind(1, guid).bind(2, amount).run();
                        };
                    },
                    {}});

    Player player(ObjectGuid::make(GuidType::player, 7));
    bool loaded = false;
    store.load(player.guid(), [&](bool ok, std::vector<CharacterPart::Apply> applies) {
        loaded = ok;
        for (auto& apply : applies) apply(player);
    });
    TF_CHECK(loaded);
    TF_CHECK_EQ(player.get<Gold>()->amount, 150);

    player.get<Gold>()->amount = 99;
    bool saved = false;
    store.save(player, [&](bool ok) { saved = ok; });
    TF_CHECK(saved);
    auto s = worker.startup_connection().prepare("SELECT amount FROM character_gold WHERE guid = 7");
    s.step();
    TF_CHECK_EQ(s.column_int(0), 99);
}
