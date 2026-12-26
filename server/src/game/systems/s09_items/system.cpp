// System 09 · Objetos (docs/sistemas/09-objetos.md).
//
//   install: loads and validates server/data/s09_items/*.json (no start if a
//            template is wrong), reserves the first guid block, provides
//            IItems, registers the "s09_items" CharacterPart CMSG_ITEM_QUERY
//            and CMSG_USE_ITEM (use_item.cpp).
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/game_events.hpp"
#include "game/core/system.hpp"
#include "game/systems/s09_items/items_service.hpp"
#include "game/systems/s09_items/use_item.hpp"
#include "game/world.hpp"

#include <memory>
#include <unordered_map>

namespace tf {
namespace {

using s09::ItemInstances;
using s09::ItemsService;

class ItemsSystem final : public System {
public:
    std::string_view name() const override { return "s09_items"; }

    bool install(World& world) override {
        s09::CatalogFiles files;
        const std::pair<const char*, nlohmann::json*> sources[] = {
            {"s09_items/items.json", &files.items},
            {"s09_items/item_texts.es-ES.json", &files.texts},
            {"s09_items/proficiency.json", &files.proficiency},
            {"s09_items/durability.json", &files.durability}};
        for (const auto& [path, target] : sources) {
            auto data = world.content().load_merged(path);
            if (!data) {
                log::error("items.content_missing", {{"file", path}});
                return false;
            }
            *target = std::move(*data);
        }

        s09::ItemCatalog catalog;
        std::vector<std::string> errors;
        if (!catalog.load(files, world.config().get_string("Items.GameVersion", "0.1"), errors)) {
            for (const auto& error : errors) log::error("items.invalid_template", {{"error", error}});
            return false;
        }
        log::info("items.loaded", {{"templates", catalog.size()}, {"hidden_by_version", catalog.hidden_count()}});

        const auto block = static_cast<std::uint64_t>(std::max<std::int64_t>(2, world.config().get_int("Items.GuidBlockSize", 1000)));
        service_ = std::make_shared<ItemsService>(world, std::move(catalog), block);
        try {
            service_->reserve_first_block();
        } catch (const std::exception& e) {
            log::error("items.guid_block_failed", {{"error", e.what()}});
            return false;
        }
        world.services().provide<IItems>(service_);
        query_limit_ = static_cast<std::uint32_t>(world.config().get_int("Items.QueryRateLimit", 20));

        use_ = std::make_shared<s09::UseItem>(world, *service_, static_cast<std::uint32_t>(world.config().get_int("Items.UseRateLimit", 5)));
        world.opcodes().add(Opcode::CMSG_USE_ITEM, SessionState::in_world,
                            [use = use_](Session& session, Packet& packet) { use->handle(session, packet); });
        world.events().subscribe<SessionClosed>([use = use_](const SessionClosed& e) { use->forget_session(e.session_id); });

        add_character_part(world);
        world.opcodes().add(Opcode::CMSG_ITEM_QUERY, SessionState::in_world,
                            [this, &world](Session& session, Packet& packet) { handle_query(world, session, packet); });
        world.events().subscribe<SessionClosed>([this](const SessionClosed& e) { query_windows_.erase(e.session_id); });
        world.events().subscribe<PlayerEnteredWorld>([this, &world](const PlayerEnteredWorld& e) {
            if (Player* player = world.find_player(e.player)) service_->send_all_instance_data(*player);
        });
        return true;
    }

private:
    struct QueryWindow { std::uint64_t start_ms = 0; std::uint32_t count = 0; };

    void handle_query(World& world, Session& session, Packet& packet) {
        auto entry = packet.payload.read_u32();
        if (!entry || packet.payload.remaining() != 0) {
            reject("malformed", session);
            return;
        }
        auto& window = query_windows_[session.id()];
        if (world.now_ms() - window.start_ms >= 1000 || window.count == 0) {
            window.start_ms = world.now_ms();
            window.count = 0;
        }
        if (++window.count > query_limit_) {
            reject("rate_limited", session);
            return;
        }
        service_->write_query_response(*entry, session);
    }

    static void reject(const char* reason, const Session& session) {
        metrics().increment(std::string("item_request_rejected_total{opcode=CMSG_ITEM_QUERY,reason=") + reason + "}");
        log::debug("item.request_rejected",
                   {{"opcode", "CMSG_ITEM_QUERY"}, {"reason", reason}, {"character_guid", session.player_guid()}});
    }

    void add_character_part(World& world) {
        std::weak_ptr<ItemsService> weak = service_;
        CharacterPart part;
        part.name = "s09_items";
        part.load = [weak](db::Database& db, ObjectGuid guid) -> CharacterPart::Apply {
            std::vector<ItemInstance> rows;
            // The bags are saved a while after an instance changes. If the server died in
            // between, the saved bags rule: their count is the good one, and what was merged
            // or handed over after that save is still there. Only what was used up stays gone
            // (10 empties its slot).
            auto q = db.prepare(
                "SELECT i.guid, i.entry, COALESCE(c.count, i.count), i.durability, i.bound, i.charges, i.creator_guid, i.blessing_bonus_pct"
                " FROM item_instance i LEFT JOIN character_inventory c ON c.item_guid = i.guid AND c.owner_guid = i.owner_guid"
                " WHERE i.owner_guid = ?1 AND (i.location = 1 OR (i.location = 9 AND c.item_guid IS NOT NULL AND NOT EXISTS"
                " (SELECT 1 FROM item_ledger l WHERE l.item_guid = i.guid AND l.event = 'DESTROY' AND l.reason = 'USE')))");
            q.bind(1, static_cast<std::int64_t>(guid.counter()));
            while (q.step()) {
                ItemInstance item;
                item.guid = static_cast<std::uint64_t>(q.column_int(0));
                item.entry = static_cast<std::uint32_t>(q.column_int(1));
                item.count = static_cast<std::uint32_t>(q.column_int(2));
                item.durability = static_cast<std::uint32_t>(q.column_int(3));
                item.bound = q.column_int(4) != 0;
                item.charges = static_cast<std::uint16_t>(q.column_int(5));
                if (!q.column_is_null(6)) item.creator = ObjectGuid::make(GuidType::player, static_cast<std::uint64_t>(q.column_int(6)));
                item.blessing_bonus_pct = static_cast<std::uint8_t>(q.column_int(7));
                rows.push_back(item);
            }
            return [weak, rows](Player& player) {
                auto service = weak.lock();
                auto& store = player.get_or_add<ItemInstances>();
                store.items.clear();
                for (ItemInstance item : rows) {
                    const ItemInfo* info = service ? service->info(item.entry) : nullptr;
                    if (!info) {  // template removed or hidden: keep the row, do not hand it out
                        log::warn("items.unknown_template", {{"guid", item.guid}, {"entry", item.entry}});
                        continue;
                    }
                    item.max_durability = info->max_durability + info->max_durability * item.blessing_bonus_pct / 100;
                    item.durability = std::min(item.durability, item.max_durability);  // R21
                    store.items[item.guid] = item;
                }
            };
        };
        part.snapshot = [](const Player& player) -> CharacterPart::Write {
            std::vector<ItemInstance> items;
            if (const auto* store = player.get<ItemInstances>()) {
                for (const auto& [guid, item] : store->items) items.push_back(item);
            }
            const std::uint64_t owner = player.guid().counter();
            return [items, owner](db::Database& db) {
                const auto now = db::unix_now();
                for (const auto& item : items) {
                    auto upsert = db.prepare(
                        "INSERT INTO item_instance (guid, entry, owner_guid, location, count, durability, bound, charges,"
                        " creator_guid, blessing_bonus_pct, created_source, created_at)"
                        " VALUES (?1, ?2, ?3, 1, ?4, ?5, ?6, ?7, ?8, ?9, 'UNKNOWN', ?10)"
                        " ON CONFLICT(guid) DO UPDATE SET owner_guid = excluded.owner_guid, location = 1,"
                        " count = excluded.count, durability = excluded.durability, bound = excluded.bound,"
                        " charges = excluded.charges, blessing_bonus_pct = excluded.blessing_bonus_pct,"
                        " version = version + 1");
                    upsert.bind(1, static_cast<std::int64_t>(item.guid))
                        .bind(2, item.entry)
                        .bind(3, static_cast<std::int64_t>(owner))
                        .bind(4, item.count)
                        .bind(5, item.durability)
                        .bind(6, item.bound ? 1 : 0)
                        .bind(7, static_cast<int>(item.charges));
                    if (item.creator.empty()) upsert.bind_null(8);
                    else upsert.bind(8, static_cast<std::int64_t>(item.creator.counter()));
                    upsert.bind(9, static_cast<int>(item.blessing_bonus_pct)).bind(10, now).run();
                }
            };
        };
        part.erase = [](db::Database& db, ObjectGuid guid) {
            // Logical delete: the rows stay for the audit (location 9).
            db.prepare("UPDATE item_instance SET location = 9, version = version + 1 WHERE owner_guid = ?1 AND location = 1")
                .bind(1, static_cast<std::int64_t>(guid.counter()))
                .run();
        };
        world.characters().add_part(std::move(part));
    }

    std::shared_ptr<ItemsService> service_;
    std::shared_ptr<s09::UseItem> use_;
    std::uint32_t query_limit_ = 20;
    std::unordered_map<std::uint64_t, QueryWindow> query_windows_;
};

}  // namespace

namespace systems {
std::unique_ptr<System> make_s09_items() { return std::make_unique<ItemsSystem>(); }
}  // namespace systems

}  // namespace tf
