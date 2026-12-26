// System 18 · Brechas y JcJ (docs/sistemas/18-brechas-y-jcj.md).
//
// Wires the pieces together:
//   battles.*   the 6-hour battle cycle (choices, snapshot, resolution, rewards)
//   formula.*   the pure, integer, versioned battle formula
//   honor.*     IHonor and world PvP kills
//   chronicle.* the Spanish chronicle from templates
//   schedule.*  bells in Madrid time (EU summer-time rules)
#include "common/db/database.hpp"
#include "common/log.hpp"
#include "game/core/game_events.hpp"
#include "game/core/system.hpp"
#include "game/systems/s18_breaches/battles.hpp"
#include "game/systems/s18_breaches/clock.hpp"
#include "game/systems/s18_breaches/content.hpp"
#include "game/systems/s18_breaches/honor.hpp"
#include "game/world.hpp"

#include <memory>

namespace tf {

namespace {

using namespace tf::breaches;

BattleSettings read_settings(const Config& config) {
    BattleSettings s;
    if (auto hours = parse_hour_list(config.get_string("Breaches.BellHours", "0,6,12,18")); !hours.empty()) {
        s.schedule.bell_hours = hours;
    }
    s.schedule.utc_offset_minutes = static_cast<int>(config.get_int("Breaches.UtcOffsetMinutes", 60));
    s.schedule.eu_summer_time = config.get_bool("Breaches.EuSummerTime", true);
    s.lock_seconds = config.get_int("Breaches.LockMinutes", 5) * 60;
    s.warning_minutes = parse_int_list(config.get_string("Breaches.WarningMinutes", "30,15,5"), 1, 24 * 60);
    s.min_level = static_cast<std::uint8_t>(config.get_int("Breaches.MinLevel", 10));
    s.choice_cooldown_ms = static_cast<std::uint64_t>(config.get_int("Breaches.ChoiceCooldownSeconds", 10)) * 1000;
    s.state_cooldown_ms = static_cast<std::uint64_t>(config.get_int("Breaches.StateCooldownSeconds", 5)) * 1000;
    s.min_online_seconds = config.get_int("Breaches.MinOnlineMinutes", 10) * 60;
    s.chronicle_history = static_cast<std::uint32_t>(config.get_int("Breaches.ChronicleHistory", 28));
    s.world_seed = static_cast<std::uint64_t>(config.get_int("Breaches.WorldSeed", 0));
    return s;
}

// character_pvp is read and written through the character store (24).
CharacterPart pvp_part() {
    CharacterPart part;
    part.name = "s18_breaches";
    part.load = [](db::Database& db, ObjectGuid guid) -> CharacterPart::Apply {
        auto q = db.prepare(
            "SELECT honor_total, honor_season, honorable_kills_total, dishonorable_kills_total, show_in_chronicle"
            " FROM character_pvp WHERE character_guid = ?1");
        q.bind(1, static_cast<std::int64_t>(guid.raw));
        PvpState loaded;
        if (q.step()) {
            loaded.honor_total = static_cast<std::uint32_t>(q.column_int(0));
            loaded.honor_season = static_cast<std::uint32_t>(q.column_int(1));
            loaded.honorable_kills_total = static_cast<std::uint32_t>(q.column_int(2));
            loaded.dishonorable_kills_total = static_cast<std::uint32_t>(q.column_int(3));
            loaded.show_in_chronicle = q.column_int(4) != 0;
        }
        return [loaded](Player& player) { player.get_or_add<PvpState>() = loaded; };
    };
    part.snapshot = [](const Player& player) -> CharacterPart::Write {
        const PvpState s = player.get<PvpState>() ? *player.get<PvpState>() : PvpState{};
        const auto guid = static_cast<std::int64_t>(player.guid().raw);
        return [s, guid](db::Database& db) {
            db.prepare(
                  "INSERT INTO character_pvp (character_guid, honor_total, honor_season, honorable_kills_total,"
                  " dishonorable_kills_total, show_in_chronicle) VALUES (?1, ?2, ?3, ?4, ?5, ?6)"
                  " ON CONFLICT(character_guid) DO UPDATE SET honor_total = ?2, honor_season = ?3,"
                  " honorable_kills_total = ?4, dishonorable_kills_total = ?5, show_in_chronicle = ?6")
                .bind(1, guid)
                .bind(2, s.honor_total)
                .bind(3, s.honor_season)
                .bind(4, s.honorable_kills_total)
                .bind(5, s.dishonorable_kills_total)
                .bind(6, s.show_in_chronicle ? 1 : 0)
                .run();
        };
    };
    // A deleted character loses its PvP data and its pending choice (R11).
    part.erase = [](db::Database& db, ObjectGuid guid) {
        const auto id = static_cast<std::int64_t>(guid.raw);
        db.prepare("DELETE FROM character_pvp WHERE character_guid = ?1").bind(1, id).run();
        db.prepare("DELETE FROM battle_choice WHERE character_guid = ?1 AND battle_id IN"
                   " (SELECT battle_id FROM battle_cycle WHERE status = 'open')")
            .bind(1, id)
            .run();
        db.prepare("DELETE FROM breach_presence WHERE character_guid = ?1").bind(1, id).run();
    };
    return part;
}

class BreachesSystem final : public System {
public:
    std::string_view name() const override { return "s18_breaches"; }

    bool install(World& world) override {
        auto content = load_breach_content(world.content());
        if (!content) {
            log::error("s18.content_invalid", {{"errors", world.content().errors().size()}});
            return false;
        }
        auto shared = std::make_shared<const BreachContent>(std::move(*content));
        auto clock = [&world] {
            const auto* c = world.services().get<IBreachClock>();
            return c ? c->utc_now() : db::unix_now();
        };
        honor_ = std::make_shared<HonorService>(world, *shared, clock);
        battles_ = std::make_shared<BreachBattles>(world, shared, read_settings(world.config()), honor_, clock);
        content_ = shared;
        battles_->load(world.characters_db().startup_connection());
        battles_->register_handlers();

        world.services().provide<IHonor>(honor_);
        world.services().provide<IBreaches>(battles_);
        world.characters().add_part(pvp_part());

        auto honor = honor_;
        world.events().subscribe<PlayerEnteredWorld>([honor, &world](const PlayerEnteredWorld& e) {
            if (const Player* player = world.find_player(e.player)) honor->send_chronicle_opt_in(*player);
        });
        world.events().subscribe<PlayerDied>([honor](const PlayerDied& e) { honor->on_player_died(e.player, e.killer); });
        world.events().subscribe<PlayerResurrected>([honor](const PlayerResurrected& e) { honor->on_player_resurrected(e.player); });
        world.events().subscribe<CreatureKilled>(
            [honor](const CreatureKilled& e) { honor->on_creature_killed(e.creature, e.entry, e.killer); });
        return true;
    }

    void update(World&, std::chrono::milliseconds) override { battles_->update(); }

private:
    std::shared_ptr<const BreachContent> content_;
    std::shared_ptr<HonorService> honor_;
    std::shared_ptr<BreachBattles> battles_;
};

}  // namespace

namespace systems {
std::unique_ptr<System> make_s18_breaches() { return std::make_unique<BreachesSystem>(); }
}  // namespace systems

}  // namespace tf
