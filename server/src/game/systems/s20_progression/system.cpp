// Factory and installation of system 20 (docs/sistemas/20-progresion-extra.md):
// achievements, titles, statistics and season leaderboards.
#include "common/log.hpp"
#include "game/core/contracts/s01_accounts.hpp"
#include "game/core/contracts/s19_moderation.hpp"
#include "game/core/game_events.hpp"
#include "game/core/system.hpp"
#include "game/systems/s20_progression/leaderboards.hpp"
#include "game/systems/s20_progression/progression.hpp"
#include "game/world.hpp"

#include <algorithm>
#include <charconv>
#include <memory>

namespace tf::systems {

namespace {

std::optional<std::uint32_t> parse_id(const std::string& text) {
    std::uint32_t value = 0;
    const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (ec != std::errc() || end != text.data() + text.size()) return std::nullopt;
    return value;
}

class ProgressionSystem final : public System {
public:
    std::string_view name() const override { return "s20_progression"; }

    bool install(World& world) override {
        auto& content = world.content();
        auto achievements = content.load("s20_progression/achievements.json");
        auto titles = content.load("s20_progression/titles.json");
        auto seasons = content.load("s20_progression/seasons.json");
        if (!achievements || !titles || !seasons) {
            log::error("progression.content_missing");
            return false;
        }
        auto catalog = std::make_shared<s20::Catalog>();
        const auto errors = catalog->load(*achievements, *titles, *seasons);
        for (const auto& error : errors) {
            log::error("progression.content_invalid", {{"error", error}});
            content.add_error("s20_progression: " + error);
        }
        if (!errors.empty()) return false;

        const auto& config = world.config();
        auto read = [&](const char* key, std::int64_t fallback, std::int64_t min, std::int64_t max) {
            return std::clamp(config.get_int(key, fallback), min, max);
        };
        s20::Settings settings;
        settings.leaderboard_interval_s = static_cast<std::uint32_t>(read("Progression.LeaderboardIntervalSeconds", 3600, 60, 86'400));
        settings.page_size = static_cast<std::uint32_t>(read("Progression.LeaderboardPageSize", 25, 1, 100));
        settings.announce_radius = static_cast<float>(read("Progression.AnnounceRadius", 20, 1, 200));
        settings.criteria_flush_ms = static_cast<std::uint32_t>(read("Progression.CriteriaFlushMs", 1000, 0, 60'000));
        settings.save_on_achievement = read("Progression.SaveOnAchievement", 1, 0, 1) != 0;

        progression_ = std::make_shared<s20::Progression>(world, settings, std::move(catalog));
        leaderboards_ = std::make_shared<s20::Leaderboards>(world, progression_);
        auto& startup = world.characters_db().startup_connection();
        progression_->load_realm_firsts(startup);
        leaderboards_->load(startup);

        world.services().provide<IProgression>(progression_);
        // Not a contract: lets this system's tests run a leaderboard batch on demand.
        world.services().provide<s20::Leaderboards>(leaderboards_);
        world.characters().add_part(progression_->make_character_part());
        progression_->subscribe(world.events());

        auto p = progression_;
        auto l = leaderboards_;
        auto& opcodes = world.opcodes();
        opcodes.add(Opcode::CMSG_ACHIEVEMENT_LIST_QUERY, SessionState::in_world, [p](Session& s, Packet& pk) { p->handle_achievement_list_query(s, pk); });
        opcodes.add(Opcode::CMSG_SET_TITLE, SessionState::in_world, [p](Session& s, Packet& pk) { p->handle_set_title(s, pk); });
        opcodes.add(Opcode::CMSG_SET_PRIVACY, SessionState::in_world, [p](Session& s, Packet& pk) { p->handle_set_privacy(s, pk); });
        opcodes.add(Opcode::CMSG_STATISTICS_QUERY, SessionState::in_world, [p](Session& s, Packet& pk) { p->handle_statistics_query(s, pk); });
        opcodes.add(Opcode::CMSG_LEADERBOARD_QUERY, SessionState::in_world, [l](Session& s, Packet& pk) { l->handle_query(s, pk); });

        world.events().subscribe<PlayerEnteredWorld>([p, &world](const PlayerEnteredWorld& e) {
            if (Player* player = world.find_player(e.player)) p->on_enter_world(*player);
        });
        return true;
    }

    void update(World& world, std::chrono::milliseconds elapsed) override {
        if (!started_) {
            started_ = true;
            leaderboards_->run_batch();  // closes the seasons that ended while the server was down
        }
        if (!commands_registered_) register_commands(world);
        progression_->update();
        leaderboards_->update(elapsed);
    }

private:
    // R14: GMs grant and revoke titles, with a reason and an audit row.
    // Commands are a service of 19: asked for when used, so registered on the
    // first tick it exists.
    void register_commands(World& world) {
        auto* commands = world.services().get<ICommands>();
        if (!commands) return;
        commands_registered_ = true;
        auto p = progression_;
        commands->register_command(
            "title", "title.manage", 2, ".title grant|revoke <personaje> <id_título> [motivo]",
            [p, &world](CommandContext& ctx) -> std::string {
                if (ctx.args.size() < 3) return "Uso: .title grant|revoke <personaje> <id_título> [motivo]";
                const std::string& action = ctx.args[0];
                Player* target = world.find_player_by_name(ctx.args[1]);
                const auto title_id = parse_id(ctx.args[2]);
                if (!target) return "Ese personaje no está conectado.";
                if (!title_id || !p->catalog().title(*title_id)) return "Ese título no existe.";
                std::string reason;
                for (std::size_t i = 3; i < ctx.args.size(); ++i) reason += (i > 3 ? " " : "") + ctx.args[i];
                bool done = false;
                if (action == "grant") {
                    done = p->grant_title(*target, *title_id, "gm");
                } else if (action == "revoke") {
                    if (reason.empty()) return "Retirar un título necesita un motivo.";
                    done = p->revoke_title(*target, *title_id);
                } else {
                    return "Acción desconocida: usa grant o revoke.";
                }
                const std::uint32_t actor = ctx.player ? ctx.player->account_id : 0;
                if (auto* accounts = world.services().get<IAccounts>()) {
                    accounts->log_gm_action(actor, "title.manage", target->account_id, target->guid().counter(), done,
                                            action + " title " + std::to_string(*title_id) + (reason.empty() ? "" : ": " + reason));
                }
                log::info("title.gm_action", {{"action", action}, {"title_id", *title_id}, {"actor_account", actor},
                                              {"target_guid", target->guid().counter()}, {"done", done}});
                if (!done) return action == "grant" ? "Ya tiene ese título." : "No tiene ese título.";
                return action == "grant" ? "Título concedido." : "Título retirado.";
            });
    }

    std::shared_ptr<s20::Progression> progression_;
    std::shared_ptr<s20::Leaderboards> leaderboards_;
    bool started_ = false;
    bool commands_registered_ = false;
};

}  // namespace

std::unique_ptr<System> make_s20_progression() { return std::make_unique<ProgressionSystem>(); }

}  // namespace tf::systems
