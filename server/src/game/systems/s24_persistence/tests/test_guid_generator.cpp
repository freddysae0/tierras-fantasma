// Persistent GUIDs (docs/sistemas/24-persistencia.md, R14-R15).
#include "common/db/database.hpp"
#include "game/core/guid_generator.hpp"
#include "s24_temp.hpp"
#include "tests/support/test_world.hpp"
#include "tests/tf_test.hpp"

using namespace tf;

namespace {

void insert_item(db::Database& db, ObjectGuid guid) {
    db.prepare("INSERT INTO character_item (item_guid) VALUES (?1)")
        .bind(1, static_cast<std::int64_t>(guid.counter()))
        .run();
}

}  // namespace

TF_TEST(guid_generator_counts_per_type_from_one) {
    auto db = db::Database::open(":memory:");
    GuidGenerator guids(db.get());
    TF_CHECK(guids.next(GuidType::item) == ObjectGuid::make(GuidType::item, 1));
    TF_CHECK(guids.next(GuidType::item) == ObjectGuid::make(GuidType::item, 2));
    TF_CHECK(guids.next(GuidType::corpse) == ObjectGuid::make(GuidType::corpse, 1));
}

TF_TEST(guid_generator_seeds_from_the_max_of_every_source) {
    auto db = db::Database::open(":memory:");
    db->exec("CREATE TABLE character_item (item_guid INTEGER); INSERT INTO character_item VALUES (5), (41);");
    db->exec("CREATE TABLE mail_item (item_guid INTEGER); INSERT INTO mail_item VALUES (77);");
    GuidGenerator guids(db.get());
    TF_CHECK(guids.add_source(GuidType::item, "character_item", "item_guid"));
    TF_CHECK(guids.add_source(GuidType::item, "mail_item", "item_guid"));
    TF_CHECK_EQ(guids.next(GuidType::item).counter(), 78u);
}

TF_TEST(guid_generator_rejects_unsafe_table_names) {
    auto db = db::Database::open(":memory:");
    GuidGenerator guids(db.get());
    TF_CHECK(!guids.add_source(GuidType::item, "t; DROP TABLE characters", "guid"));
    TF_CHECK(!guids.add_source(GuidType::item, "missing_table", "guid"));  // logged, not seeded
}

TF_TEST(guid_generator_never_repeats_a_saved_guid_after_restart) {
    const auto dir = tf::test::s24::fresh_folder("guids");
    const auto path = (dir / "characters.db").string();
    std::uint64_t last = 0;
    {
        auto db = db::Database::open(path);
        db->exec("CREATE TABLE character_item (item_guid INTEGER)");
        GuidGenerator guids(db.get());
        guids.add_source(GuidType::item, "character_item", "item_guid");
        for (int i = 0; i < 3; ++i) {
            const auto guid = guids.next(GuidType::item);
            insert_item(*db, guid);
            last = guid.counter();
        }
    }  // "restart": everything in memory is gone
    auto db = db::Database::open(path);
    GuidGenerator guids(db.get());
    guids.add_source(GuidType::item, "character_item", "item_guid");
    TF_CHECK(guids.next(GuidType::item).counter() > last);
}

TF_TEST(guid_generator_is_available_from_the_world) {
    tf::test::TestWorld tw;
    tw.characters_db().exec("CREATE TABLE character_item (item_guid INTEGER); INSERT INTO character_item VALUES (9);");
    TF_CHECK(tw.world().guids().add_source(GuidType::item, "character_item", "item_guid"));
    TF_CHECK_EQ(tw.world().guids().next(GuidType::item).counter(), 10u);
}
