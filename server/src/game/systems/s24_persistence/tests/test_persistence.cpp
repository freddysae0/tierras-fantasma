// System 24 while the world runs (docs/sistemas/24-persistencia.md):
// staggered saves (R9, R12), event saves (R10-R11), last_save_at (R13),
// purge (R16-R18) and periodic backups (R19-R20).
#include "common/db/database.hpp"
#include "game/core/contracts/s09_items.hpp"
#include "game/core/contracts/s24_persistence.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s24_persistence/purge.hpp"
#include "game/systems/s24_persistence/save_scheduler.hpp"
#include "s24_temp.hpp"
#include "tests/support/test_world.hpp"
#include "tests/tf_test.hpp"

#include <map>
#include <memory>
#include <optional>
#include <random>
#include <set>

using namespace tf;
using namespace std::chrono_literals;
using persistence::SaveScheduler;

namespace {

const ObjectGuid kAldara = ObjectGuid::make(GuidType::player, 1);

// A CharacterPart that counts how many times each player is saved.
std::shared_ptr<std::map<std::uint64_t, int>> count_saves(World& world) {
    auto saves = std::make_shared<std::map<std::uint64_t, int>>();
    world.characters().add_part({"test_counter",
                                 {},
                                 [saves](const Player& player) -> CharacterPart::Write {
                                     ++(*saves)[player.guid().raw];
                                     return {};
                                 },
                                 {}});
    return saves;
}

int saves_of(const std::shared_ptr<std::map<std::uint64_t, int>>& saves, const Player& player) {
    auto it = saves->find(player.guid().raw);
    return it == saves->end() ? 0 : it->second;
}

class FakeItems : public IItems {
public:
    const ItemInfo* info(std::uint32_t item_id) const override {
        auto it = items_.find(item_id);
        return it == items_.end() ? nullptr : &it->second;
    }
    bool can_use(const Player&, std::uint32_t) const override { return true; }
    std::uint64_t next_item_guid() override { return ++last_; }

    void add(std::uint32_t id, ItemQuality quality) {
        items_[id].id = id;
        items_[id].quality = quality;
    }

private:
    std::map<std::uint32_t, ItemInfo> items_;
    std::uint64_t last_ = 0;
};

std::int64_t scalar(db::Database& db, const std::string& sql) {
    auto s = db.prepare(sql);
    s.step();
    return s.column_int(0);
}

void insert_character(db::Database& db, std::int64_t guid, std::optional<std::int64_t> deleted_at) {
    auto insert = db.prepare(
        "INSERT INTO characters (guid, account_id, name, race_id, class_id, created_at, deleted_at)"
        " VALUES (?1, 1, ?2, 1, 1, 0, ?3)");
    insert.bind(1, guid).bind(2, "Pj" + std::string(1, static_cast<char>('a' + guid)));
    if (deleted_at) insert.bind(3, *deleted_at);
    else insert.bind_null(3);
    insert.run();
}

}  // namespace

// ------------------------------------------------------ SaveScheduler ---

TF_TEST(persistence_scheduler_staggers_between_half_and_one_and_a_half_intervals) {
    double next_random = 0.0;
    SaveScheduler scheduler(90'000, [&] { return next_random; });
    scheduler.track(kAldara, 1'000);
    TF_CHECK_EQ(scheduler.due_at(kAldara), 1'000u + 45'000u);  // 0.5x

    const auto bran = ObjectGuid::make(GuidType::player, 2);
    next_random = 1.0;
    scheduler.track(bran, 1'000);
    TF_CHECK_EQ(scheduler.due_at(bran), 1'000u + 135'000u);  // 1.5x

    std::mt19937 engine(1234);
    SaveScheduler real(90'000, [&] { return std::uniform_real_distribution<double>(0.0, 1.0)(engine); });
    std::set<std::uint64_t> distinct;
    for (int i = 0; i < 500; ++i) {
        const auto delay = real.next_delay();
        TF_CHECK(delay >= 45'000u && delay <= 135'000u);
        distinct.insert(delay);
    }
    TF_CHECK(distinct.size() > 100u);  // really spread, not one fixed value
}

TF_TEST(persistence_scheduler_never_returns_a_player_whose_save_is_in_flight) {
    SaveScheduler scheduler(10'000, [] { return 0.0; });  // every delay = 5 s
    scheduler.track(kAldara, 0);
    TF_CHECK(scheduler.take_due(4'999).empty());
    const auto due = scheduler.take_due(5'000);
    TF_CHECK_EQ(due.size(), 1u);
    TF_CHECK(!due[0].requested);
    TF_CHECK(scheduler.in_flight(kAldara));
    TF_CHECK(scheduler.take_due(60'000).empty());  // still in flight

    scheduler.finished(kAldara, 6'000);
    TF_CHECK_EQ(scheduler.due_at(kAldara), 11'000u);  // rescheduled with a new staggered delay
}

TF_TEST(persistence_scheduler_request_now_coalesces_and_waits_for_the_save_in_flight) {
    SaveScheduler scheduler(10'000, [] { return 0.5; });
    scheduler.track(kAldara, 0);
    scheduler.request_now(kAldara, 100);
    scheduler.request_now(kAldara, 100);
    auto due = scheduler.take_due(100);
    TF_CHECK_EQ(due.size(), 1u);  // two requests, one save
    TF_CHECK(due[0].requested);

    scheduler.request_now(kAldara, 200);  // arrives while the save is in flight
    TF_CHECK(scheduler.take_due(200).empty());
    scheduler.finished(kAldara, 300);
    due = scheduler.take_due(300);  // ... and is honoured right after it
    TF_CHECK_EQ(due.size(), 1u);
    TF_CHECK(due[0].requested);
}

// ------------------------------------------------------ in the world ---

TF_TEST(persistence_periodic_saves_follow_the_staggered_interval) {
    test::TestWorld tw({"s24_persistence"}, "Persistence.PlayerSaveIntervalSeconds = 10\n");
    TF_CHECK(tw.installed_ok());
    auto saves = count_saves(tw.world());
    auto client = tw.connect();
    auto& player = tw.spawn_player(client, {.name = "Aldara"});

    tw.advance(4'900ms);  // the earliest possible save is at 0.5 x 10 s
    TF_CHECK_EQ(saves_of(saves, player), 0);
    TF_CHECK(scalar(tw.characters_db(), "SELECT last_save_at IS NULL FROM characters") == 1);

    tw.advance(10'300ms);  // 15.2 s: past the latest possible first save (1.5 x 10 s)
    TF_CHECK(saves_of(saves, player) >= 1);
    TF_CHECK(scalar(tw.characters_db(), "SELECT last_save_at IS NOT NULL FROM characters") == 1);

    tw.advance(60'000ms);  // between 4 and 15 saves a minute at 5-15 s each
    TF_CHECK(saves_of(saves, player) >= 4);
    TF_CHECK(saves_of(saves, player) <= 15);
}

TF_TEST(persistence_event_saves_level_up_and_quest_in_the_next_tick_once) {
    test::TestWorld tw({"s24_persistence"});
    auto saves = count_saves(tw.world());
    auto client = tw.connect();
    auto& player = tw.spawn_player(client);
    tw.tick();
    TF_CHECK_EQ(saves_of(saves, player), 0);

    tw.world().events().publish(LevelUp{player.guid(), 1, 2});
    tw.world().events().publish(QuestCompleted{player.guid(), 7});
    TF_CHECK_EQ(saves_of(saves, player), 0);  // not inside the handler
    tw.tick();
    TF_CHECK_EQ(saves_of(saves, player), 1);  // two events, one save
    tw.tick();
    TF_CHECK_EQ(saves_of(saves, player), 1);
}

TF_TEST(persistence_event_saves_loot_only_when_uncommon_or_better) {
    test::TestWorld tw({"s24_persistence"});
    auto saves = count_saves(tw.world());
    auto client = tw.connect();
    auto& player = tw.spawn_player(client);

    // Without system 09 the quality is unknown: no extra save.
    tw.world().events().publish(ItemLooted{player.guid(), 100, 1, {}});
    tw.tick();
    TF_CHECK_EQ(saves_of(saves, player), 0);

    auto items = std::make_shared<FakeItems>();
    items->add(100, ItemQuality::common);
    items->add(200, ItemQuality::uncommon);
    items->add(300, ItemQuality::epic);
    tw.world().services().provide<IItems>(items);

    tw.world().events().publish(ItemLooted{player.guid(), 100, 1, {}});
    tw.tick();
    TF_CHECK_EQ(saves_of(saves, player), 0);
    tw.world().events().publish(ItemLooted{player.guid(), 200, 1, {}});
    tw.tick();
    TF_CHECK_EQ(saves_of(saves, player), 1);
    tw.world().events().publish(ItemLooted{player.guid(), 300, 1, {}});
    tw.tick();
    TF_CHECK_EQ(saves_of(saves, player), 2);
}

TF_TEST(persistence_event_saves_everyone_after_a_breach_battle) {
    test::TestWorld tw({"s24_persistence"});
    auto saves = count_saves(tw.world());
    auto c1 = tw.connect();
    auto c2 = tw.connect();
    auto& aldara = tw.spawn_player(c1, {.name = "Aldara"});
    auto& bran = tw.spawn_player(c2, {.name = "Bran", .faction = Faction::veil});
    tw.world().events().publish(BreachBattleResolved{42});
    tw.tick();
    TF_CHECK_EQ(saves_of(saves, aldara), 1);
    TF_CHECK_EQ(saves_of(saves, bran), 1);
}

TF_TEST(persistence_additional_saves_can_be_turned_off) {
    test::TestWorld tw({"s24_persistence"}, "Persistence.AdditionalSaves = 0\n");
    auto saves = count_saves(tw.world());
    auto client = tw.connect();
    auto& player = tw.spawn_player(client);
    tw.world().events().publish(LevelUp{player.guid(), 1, 2});
    tw.tick();
    TF_CHECK_EQ(saves_of(saves, player), 0);
}

TF_TEST(persistence_saves_a_player_leaving_the_world_at_once) {
    test::TestWorld tw({"s24_persistence"});
    auto saves = count_saves(tw.world());
    auto client = tw.connect();
    auto& player = tw.spawn_player(client);
    tw.world().events().publish(PlayerLeavingWorld{player.guid()});
    TF_CHECK_EQ(saves_of(saves, player), 1);  // synchronous DB in tests: already written
}

TF_TEST(persistence_service_request_save_and_purge_deadline) {
    test::TestWorld tw({"s24_persistence"}, "CharDelete.KeepDays = 10\n");
    auto* service = tw.world().services().get<IPersistence>();
    TF_CHECK(service != nullptr);
    if (!service) return;
    TF_CHECK_EQ(service->purge_at(1'000), 1'000 + 10 * 86'400);
    auto saves = count_saves(tw.world());
    auto client = tw.connect();
    auto& player = tw.spawn_player(client);
    service->request_save(player);
    tw.tick();
    TF_CHECK_EQ(saves_of(saves, player), 1);
}

// --------------------------------------------------------------- purge ---

TF_TEST(persistence_purge_erases_expired_characters_with_every_part) {
    test::TestWorld tw;  // migrations of the repository, no systems
    auto& db = tw.characters_db();
    const std::int64_t now = 100 * 86'400;
    insert_character(db, 1, now - 31 * 86'400);  // deleted 31 days ago: purge
    insert_character(db, 2, now - 1 * 86'400);   // deleted yesterday: keep
    insert_character(db, 3, std::nullopt);       // active
    db.exec("CREATE TABLE character_gold (guid INTEGER PRIMARY KEY, amount INTEGER)");
    db.exec("INSERT INTO character_gold VALUES (1, 10), (2, 20), (3, 30)");

    std::vector<CharacterPart> parts{{"gold", {}, {}, [](db::Database& d, ObjectGuid guid) {
                                          d.prepare("DELETE FROM character_gold WHERE guid = ?1")
                                              .bind(1, static_cast<std::int64_t>(guid.counter()))
                                              .run();
                                      }}};
    const auto result = persistence::purge_deleted_characters(db, parts, now, 30);
    TF_CHECK_EQ(result.scheduled, 2);
    TF_CHECK_EQ(result.purged.size(), 1u);
    TF_CHECK_EQ(scalar(db, "SELECT COUNT(*) FROM characters WHERE guid = 1"), 0);
    TF_CHECK_EQ(scalar(db, "SELECT COUNT(*) FROM character_gold WHERE guid = 1"), 0);
    TF_CHECK_EQ(scalar(db, "SELECT COUNT(*) FROM characters"), 2);
    TF_CHECK_EQ(scalar(db, "SELECT COUNT(*) FROM character_gold"), 2);
    TF_CHECK_EQ(scalar(db, "SELECT purge_at FROM character_purge WHERE guid = 2"), now - 86'400 + 30 * 86'400);
    TF_CHECK_EQ(scalar(db, "SELECT COUNT(*) FROM character_purge"), 1);
}

TF_TEST(persistence_purge_forgets_restored_characters_and_keeps_given_deadlines) {
    test::TestWorld tw;
    auto& db = tw.characters_db();
    const std::int64_t now = 100 * 86'400;
    insert_character(db, 1, now - 86'400);
    insert_character(db, 2, now - 86'400);
    persistence::purge_deleted_characters(db, {}, now, 30);
    TF_CHECK_EQ(scalar(db, "SELECT COUNT(*) FROM character_purge"), 2);

    db.exec("UPDATE characters SET deleted_at = NULL WHERE guid = 1");  // restored by 02
    // KeepDays changes to 1: guid 2 keeps its 30-day deadline.
    const auto result = persistence::purge_deleted_characters(db, {}, now + 2 * 86'400, 1);
    TF_CHECK_EQ(result.restored, 1);
    TF_CHECK(result.purged.empty());
    TF_CHECK_EQ(scalar(db, "SELECT COUNT(*) FROM character_purge"), 1);
    TF_CHECK_EQ(scalar(db, "SELECT COUNT(*) FROM characters"), 2);
}

TF_TEST(persistence_purge_runs_at_startup_in_the_world) {
    test::TestWorld tw({"s24_persistence"});
    const std::int64_t long_ago = db::unix_now() - 365 * 86'400;
    insert_character(tw.characters_db(), 5, long_ago);
    tw.tick();
    TF_CHECK_EQ(scalar(tw.characters_db(), "SELECT COUNT(*) FROM characters WHERE guid = 5"), 0);
}

// ------------------------------------------------------------- backups ---

TF_TEST(persistence_periodic_backup_writes_both_databases_with_retention) {
    const auto dir = test::s24::fresh_folder("periodic_backup");
    test::TestWorld tw({"s24_persistence"}, "Persistence.BackupIntervalMinutes = 1\nPersistence.BackupKeep = 1\n"
                                            "Persistence.BackupDir = " + dir.generic_string() + "\n");
    TF_CHECK(tw.installed_ok());
    tw.advance(59'000ms, 1'000ms);
    TF_CHECK(std::filesystem::is_empty(dir));
    tw.advance(2'000ms, 1'000ms);

    std::size_t auth = 0, characters = 0;
    for (const auto& entry : std::filesystem::directory_iterator(dir)) {
        const auto name = entry.path().filename().string();
        if (name.starts_with("auth-")) ++auth;
        if (name.starts_with("characters-")) ++characters;
    }
    TF_CHECK_EQ(auth, 1u);
    TF_CHECK_EQ(characters, 1u);

    // The copy is a real database with the migrated schema.
    for (const auto& entry : std::filesystem::directory_iterator(dir)) {
        if (!entry.path().filename().string().starts_with("characters-")) continue;
        auto copy = db::Database::open(entry.path().string());
        TF_CHECK_EQ(scalar(*copy, "SELECT COUNT(*) FROM schema_migrations WHERE name = '24_001_persistence.sql'"), 1);
    }
}
