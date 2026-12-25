// System 22 · World generation by seed (docs/sistemas/22-generacion-del-mundo.md).
//
// - Loads the shared catalogues and worldgen.json, builds the layout
//   (regions, points of interest) and provides ITerrain.
// - Streams chunks: SMSG_CHUNK_AVAILABLE when a player enters the world or
//   changes chunk, SMSG_CHUNK_DATA for the CMSG_CHUNK_REQUEST in its radius.
// - Drops cached chunks nobody is near (hysteresis).
#include "common/log.hpp"
#include "common/metrics.hpp"
#include "game/core/game_events.hpp"
#include "game/core/system.hpp"
#include "game/systems/s22_worldgen/world_terrain.hpp"
#include "game/world.hpp"

#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <map>
#include <utility>

namespace tf {
namespace {

using namespace worldgen;

// Chunks already sent to this player while they stay in its radius (R17), with
// their version: one that has changed can be asked for again.
struct ChunkStreamState : Component {
    std::uint32_t map_id = kContinentMapId;
    std::map<std::pair<std::int32_t, std::int32_t>, std::uint32_t> sent;
};

constexpr std::uint64_t kSweepIntervalMs = 1000;

class WorldgenSystem final : public System {
public:
    std::string_view name() const override { return "s22_worldgen"; }

    bool install(World& world) override {
        const Config& config = world.config();
        radius_ = static_cast<int>(std::max<std::int64_t>(0, config.get_int("Worldgen.ChunkRadius", 1)));
        unload_delay_ms_ = static_cast<std::uint64_t>(std::max<std::int64_t>(0, config.get_int("Worldgen.UnloadDelaySeconds", 60))) * 1000;

        const auto start = std::chrono::steady_clock::now();
        std::string error;
        ObjectTypes object_types;
        auto generator = load_generator(world, object_types, error);
        if (!generator || !generator->build_layout(error)) {
            log::error("worldgen.layout_failed", {{"reason", error}});
            return false;
        }
        const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - start);
        std::size_t land = 0;
        for (const auto& region : generator->regions()) land += region.land ? 1 : 0;
        log::info("worldgen.layout_ready", {{"seed", generator->seed()},
                                            {"generator_version", generator->settings().generator_version},
                                            {"map_chunks", generator->map_chunks()},
                                            {"regions", generator->regions().size()},
                                            {"land_regions", land},
                                            {"pois", generator->points_of_interest().size()},
                                            {"duration_ms", static_cast<std::int64_t>(ms.count())}});

        terrain_ = std::make_shared<WorldTerrain>(std::move(generator), [&world] { return world.now_ms(); });
        terrain_->set_blueprint_source(world.content().root(), std::move(object_types));
        terrain_->on_static_map_changed([this, &world](std::uint32_t map_id) {
            world.for_each_player([&](Player& player) {
                if (player.position.map_id == map_id) send_available(world, player);
            });
        });
        world.services().provide<ITerrain>(terrain_);  // replaces the core's FlatTerrain

        world.opcodes().add(Opcode::CMSG_CHUNK_REQUEST, SessionState::in_world,
                            [this, &world](Session& session, Packet& packet) { handle_request(world, session, packet); });
        world.events().subscribe<PlayerEnteredWorld>([this, &world](const PlayerEnteredWorld& e) {
            if (Player* player = world.find_player(e.player)) send_available(world, *player);
        });
        world.events().subscribe<EntityMoved>([this, &world](const EntityMoved& e) {
            if (e.entity.type() != GuidType::player) return;
            const bool changed = e.from.map_id != e.to.map_id || chunk_of(e.from.x) != chunk_of(e.to.x) ||
                                 chunk_of(e.from.y) != chunk_of(e.to.y);
            if (!changed) return;
            if (Player* player = world.find_player(e.entity)) send_available(world, *player);
        });
        return true;
    }

    void update(World& world, std::chrono::milliseconds /*elapsed*/) override {
        if (world.now_ms() < next_sweep_ms_) return;
        next_sweep_ms_ = world.now_ms() + kSweepIntervalMs;
        // Hysteresis: chunks are generated at `radius` and kept at `radius + 1`.
        ChunkCache& cache = terrain_->cache();
        world.for_each_player([&](Player& player) {
            if (player.position.map_id != kContinentMapId) return;
            const auto pcx = chunk_of(player.position.x);
            const auto pcy = chunk_of(player.position.y);
            for (int dy = -(radius_ + 1); dy <= radius_ + 1; ++dy) {
                for (int dx = -(radius_ + 1); dx <= radius_ + 1; ++dx) cache.touch(pcx + dx, pcy + dy, world.now_ms());
            }
        });
        cache.sweep(world.now_ms(), unload_delay_ms_);
    }

private:
    static std::unique_ptr<WorldGenerator> load_generator(World& world, ObjectTypes& object_types, std::string& error) {
        const Config& config = world.config();
        std::filesystem::path shared = config.get_string("Worldgen.SharedDataDir", "");
        if (shared.empty()) shared = TF_SHARED_DATA_DIR;
        auto terrain = read_json_file(shared / "terrain.json", error);
        if (!terrain) return nullptr;
        auto objects = read_json_file(shared / "world_objects.json", error);
        if (!objects || !load_object_types(*objects, object_types, error)) return nullptr;
        auto characters = read_json_file(shared / "characters.json", error);
        if (!characters) return nullptr;
        auto settings = world.content().load("s22_worldgen/worldgen.json");
        if (!settings) {
            error = "cannot load s22_worldgen/worldgen.json";
            return nullptr;
        }
        auto data = load_worldgen_data(*terrain, *objects, *characters, *settings, error);
        if (!data) return nullptr;
        data->settings.seed = static_cast<std::uint64_t>(config.get_int("Worldgen.Seed", 1347));
        data->settings.map_chunks = static_cast<int>(std::clamp<std::int64_t>(config.get_int("Worldgen.MapChunks", 64), 4, 1024));
        return std::make_unique<WorldGenerator>(std::move(*data));
    }

    bool in_radius(const Player& player, std::int32_t cx, std::int32_t cy) const {
        return std::abs(cx - chunk_of(player.position.x)) <= radius_ && std::abs(cy - chunk_of(player.position.y)) <= radius_;
    }

    // SMSG_CHUNK_AVAILABLE: the chunks of the player's radius that exist, with their version.
    void send_available(World& world, Player& player) {
        auto& state = player.get_or_add<ChunkStreamState>();
        const std::uint32_t map_id = player.position.map_id;
        if (state.map_id != map_id) state.sent.clear();
        state.map_id = map_id;
        // Forget what left the radius or has changed: it can be requested again.
        std::erase_if(state.sent, [&](const auto& c) {
            const auto [cx, cy] = c.first;
            return !in_radius(player, cx, cy) || terrain_->chunk_version(map_id, cx, cy) != c.second;
        });
        if (map_id != kContinentMapId && !terrain_->static_map(map_id)) return;

        const auto pcx = chunk_of(player.position.x);
        const auto pcy = chunk_of(player.position.y);
        struct Available {
            std::int32_t cx, cy;
            std::uint32_t version;
        };
        std::vector<Available> chunks;
        for (int dy = -radius_; dy <= radius_; ++dy) {
            for (int dx = -radius_; dx <= radius_; ++dx) {
                if (const auto version = terrain_->chunk_version(map_id, pcx + dx, pcy + dy)) {
                    chunks.push_back({pcx + dx, pcy + dy, *version});
                }
            }
        }
        if (chunks.size() > 255) chunks.resize(255);  // u8 count in the protocol
        ByteBuffer payload;
        payload.write_u16(static_cast<std::uint16_t>(map_id));
        payload.write_u8(static_cast<std::uint8_t>(chunks.size()));
        for (const auto& chunk : chunks) {
            payload.write_i32(chunk.cx);
            payload.write_i32(chunk.cy);
            payload.write_u32(chunk.version);
        }
        world.send_to(player, {Opcode::SMSG_CHUNK_AVAILABLE, std::move(payload)});
    }

    // CMSG_CHUNK_REQUEST: map_id u16, chunks [cx i32, cy i32].
    void handle_request(World& world, Session& session, Packet& packet) {
        Player* player = world.player_of(session);
        if (!player) return;
        auto map_id = packet.payload.read_u16();
        auto count = packet.payload.read_u8();
        if (!map_id || !count || packet.payload.remaining() < static_cast<std::size_t>(*count) * 8) {
            metrics().increment("worldgen.malformed_request");
            return;
        }
        std::vector<std::pair<std::int32_t, std::int32_t>> wanted;
        for (int i = 0; i < *count; ++i) {
            const auto cx = packet.payload.read_i32().value_or(0);
            const auto cy = packet.payload.read_i32().value_or(0);
            wanted.emplace_back(cx, cy);
        }
        auto& state = player->get_or_add<ChunkStreamState>();
        for (const auto& [cx, cy] : wanted) {
            const auto version = terrain_->chunk_version(*map_id, cx, cy);
            if (*map_id != player->position.map_id || !version || !in_radius(*player, cx, cy)) {
                metrics().increment("worldgen.chunk_request_rejected");
                continue;
            }
            if (!state.sent.emplace(std::pair{cx, cy}, *version).second) {
                metrics().increment("worldgen.chunk_request_duplicate");
                continue;
            }
            send_chunk(session, *terrain_->chunk(*map_id, cx, cy));
        }
    }

    static void send_chunk(Session& session, const ChunkData& chunk) {
        ByteBuffer payload;
        payload.write_u16(static_cast<std::uint16_t>(chunk.map_id));
        payload.write_i32(chunk.cx);
        payload.write_i32(chunk.cy);
        payload.write_u32(chunk.version);
        payload.write_u32(chunk.decal_seed);
        payload.write_bytes(chunk.corners);
        payload.write_u8(static_cast<std::uint8_t>(chunk.objects.size()));
        for (const ChunkObject& object : chunk.objects) {
            payload.write_u16(object.kind);
            payload.write_f32(object.x);
            payload.write_f32(object.y);
        }
        session.send({Opcode::SMSG_CHUNK_DATA, std::move(payload)});
        metrics().increment("worldgen.chunks_sent");
    }

    std::shared_ptr<WorldTerrain> terrain_;
    int radius_ = 1;
    std::uint64_t unload_delay_ms_ = 60'000;
    std::uint64_t next_sweep_ms_ = 0;
};

}  // namespace

namespace systems {
std::unique_ptr<System> make_s22_worldgen() { return std::make_unique<WorldgenSystem>(); }
}  // namespace systems

}  // namespace tf
