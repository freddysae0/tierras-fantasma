// System 25 · Dungeons (docs/sistemas/25-mazmorras.md).
//
// install(): reads every server/data/s25_dungeons/*.json and the group size
// rules, provides IDungeons, and registers the opcodes of
// shared/protocol/opcodes/25-dungeons.json and the CharacterPart that saves who
// was inside a copy.
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/system.hpp"
#include "game/systems/s25_dungeons/dungeons.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <memory>
#include <set>

namespace tf::systems {

namespace {

using s25::Dungeons;

class DungeonSystem final : public System {
public:
    std::string_view name() const override { return "s25_dungeons"; }

    bool install(World& world) override {
        const Config& config = world.config();
        const auto positive = [&](const char* key, std::int64_t fallback) {
            return static_cast<std::uint64_t>(std::max<std::int64_t>(0, config.get_int(key, fallback)));
        };
        s25::DungeonSettings settings;
        settings.folder = config.get_string("Dungeons.Folder", settings.folder);
        settings.max_copies = static_cast<std::uint32_t>(positive("Dungeons.MaxCopies", 100));
        settings.max_new_copies_per_hour = static_cast<std::uint32_t>(positive("Dungeons.MaxNewCopiesPerHour", 5));
        settings.empty_ms = positive("Dungeons.EmptyMinutes", 30) * 60'000;
        settings.kick_ms = positive("Dungeons.KickSeconds", 60) * 1000;
        settings.seal_ms = positive("Dungeons.SealSeconds", 3) * 1000;
        settings.entrance_range = static_cast<float>(positive("Dungeons.EntranceRangeTiles", 3));

        ContentStore& content = world.content();
        std::string error;
        const auto sizes_json = content.load("s25_dungeons/rules/group_size.json");
        const auto sizes = sizes_json ? s25::parse_group_size(*sizes_json, error) : std::nullopt;
        if (!sizes) return fail(content, error);
        const auto texts_json = content.load("s25_dungeons/rules/texts.json");
        if (!texts_json) return false;  // the store has already noted why
        s25::DungeonTexts texts;
        texts.leave_group = texts_json->value("leave_group", std::string());
        texts.waiting = texts_json->value("waiting", std::string());
        texts.your_turn = texts_json->value("your_turn", std::string());
        if (texts.leave_group.empty() || texts.waiting.empty() || texts.your_turn.empty()) {
            return fail(content, "rules/texts.json: a text is missing");
        }
        std::vector<s25::Dungeon> dungeons;
        std::set<std::uint32_t> ids;
        for (const auto& path : content.list(settings.folder)) {
            const auto json = content.load(path);
            if (!json) return false;  // the store has already noted why
            const auto file = path.substr(path.find_last_of('/') + 1);
            auto dungeon = s25::parse_dungeon(file.substr(0, file.rfind('.')), *json, error);
            if (!dungeon) return fail(content, error);
            if (!ids.insert(dungeon->id).second) return fail(content, dungeon->key + ": its id is already in use");
            dungeons.push_back(std::move(*dungeon));
        }

        service_ = std::make_shared<Dungeons>(world, std::move(settings), *sizes, std::move(texts), std::move(dungeons));
        world.services().provide<IDungeons>(service_);
        world.characters().add_part(s25::make_character_part());
        subscribe(world);
        register_opcodes(world);
        return true;
    }

    void update(World& /*world*/, std::chrono::milliseconds /*elapsed*/) override { service_->update(); }

private:
    static bool fail(ContentStore& content, const std::string& error) {
        content.add_error("s25_dungeons: " + error);
        log::error("system.install_failed", {{"system", "s25_dungeons"}, {"reason", error}});
        return false;
    }

    void subscribe(World& world) {
        auto service = service_;
        auto& events = world.events();
        events.subscribe<PlayerEnteredWorld>([&world, service](const PlayerEnteredWorld& e) {
            if (Player* player = world.find_player(e.player)) service->on_entered_world(*player);
        });
        events.subscribe<PlayerLeavingWorld>([&world, service](const PlayerLeavingWorld& e) {
            if (Player* player = world.find_player(e.player)) service->on_leaving_world(*player);
        });
        events.subscribe<EntityMoved>([&world, service](const EntityMoved& e) {
            if (e.from.map_id == e.to.map_id || e.entity.type() != GuidType::player) return;
            if (Player* player = world.find_player(e.entity)) service->on_map_changed(*player);
        });
        events.subscribe<GroupChanged>([service](const GroupChanged& e) { service->on_group_changed(e.group_id); });
        events.subscribe<EnteredCombat>([service](const EnteredCombat& e) { service->on_entered_combat(e.entity); });
        events.subscribe<CreatureKilled>([service](const CreatureKilled& e) { service->on_creature_killed(e); });
        events.subscribe<PlayerDied>([service](const PlayerDied& e) { service->on_player_died(e.player); });
    }

    void register_opcodes(World& world) {
        auto service = service_;
        auto& opcodes = world.opcodes();
        opcodes.add(Opcode::CMSG_DUNGEON_ENTER, SessionState::in_world, [&world, service](Session& session, Packet& packet) {
            Player* player = world.player_of(session);
            const auto dungeon_id = packet.payload.read_u32();
            if (!player || !dungeon_id) return metrics().increment("dungeon.malformed");
            service->handle_enter(*player, *dungeon_id);
        });
        opcodes.add(Opcode::CMSG_DUNGEON_LEAVE, SessionState::in_world, [&world, service](Session& session, Packet&) {
            if (Player* player = world.player_of(session)) service->handle_leave(*player);
        });
        opcodes.add(Opcode::CMSG_DUNGEON_RESET, SessionState::in_world, [&world, service](Session& session, Packet& packet) {
            Player* player = world.player_of(session);
            const auto dungeon_id = packet.payload.read_u32();
            if (!player || !dungeon_id) return metrics().increment("dungeon.malformed");
            service->handle_reset(*player, *dungeon_id);
        });
    }

    std::shared_ptr<Dungeons> service_;
};

}  // namespace

std::unique_ptr<System> make_s25_dungeons() { return std::make_unique<DungeonSystem>(); }

}  // namespace tf::systems
