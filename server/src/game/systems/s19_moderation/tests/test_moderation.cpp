// System 19 · GM y moderación: commands, sanctions through 01, tickets,
// reports, audit and the child safety protocol. 01 (IAccounts), 11 (IMail)
// and 18's events are replaced by fakes.
#include "common/log.hpp"
#include "game/core/console_input.hpp"
#include "game/core/contracts/s01_accounts.hpp"
#include "game/core/contracts/s03_stats.hpp"
#include "game/core/contracts/s05_combat.hpp"
#include "game/core/contracts/s11_mail.hpp"
#include "game/core/contracts/s19_moderation.hpp"
#include "game/core/contracts/s21_movement.hpp"
#include "game/core/contracts/s22_terrain.hpp"
#include "game/core/game_events.hpp"
#include "game/systems/s19_moderation/moderation.hpp"
#include "tests/support/test_world.hpp"
#include "tests/tf_test.hpp"

#include <map>
#include <sstream>

using namespace tf;

namespace {

struct AuditRow {
    std::uint32_t actor;
    std::string permission;
    std::uint32_t target;
    std::uint64_t guid;
    bool allowed;
    std::string detail;
};

// 01 as the tests need it: levels by account, permissions from 19's level
// table (the same data 01 loads), sanctions recorded.
class FakeAccounts final : public IAccounts {
public:
    explicit FakeAccounts(ICommands*& commands) : commands_(commands) {}
    std::map<std::uint32_t, std::uint8_t> levels;
    std::vector<SanctionRequest> sanctions;
    std::vector<std::uint32_t> kicked, lifted, unmuted;
    std::vector<AuditRow> audit;

    std::uint8_t access_level(std::uint32_t account) const override {
        auto it = levels.find(account);
        return it == levels.end() ? 0 : it->second;
    }
    bool has_permission(std::uint32_t account, std::string_view permission) const override {
        return commands_ && commands_->has_permission(access_level(account), permission);
    }
    bool is_muted(std::uint32_t) const override { return false; }
    void sanction(const SanctionRequest& request, SanctionCallback done) override {
        if (request.actor_account_id != 0 && access_level(request.target_account_id) >= access_level(request.actor_account_id)) {
            return done(SanctionResult::denied);
        }
        sanctions.push_back(request);
        done(SanctionResult::ok);
    }
    void lift_sanctions(std::uint32_t, std::uint32_t target, SanctionCallback done) override {
        lifted.push_back(target);
        done(SanctionResult::ok);
    }
    void lift_mute(std::uint32_t, std::uint32_t target, SanctionCallback done) override {
        unmuted.push_back(target);
        done(SanctionResult::ok);
    }
    void set_access_level(std::uint32_t, std::uint32_t, std::int32_t, std::uint8_t, SanctionCallback done) override {
        done(SanctionResult::error);
    }
    void kick_account(std::uint32_t account, SessionCloseReason) override { kicked.push_back(account); }
    void log_gm_action(std::uint32_t actor, std::string_view permission, std::uint32_t target, std::uint64_t guid,
                       bool allowed, std::string_view detail) override {
        audit.push_back({actor, std::string(permission), target, guid, allowed, std::string(detail)});
    }

private:
    ICommands*& commands_;
};

class FakeMail final : public IMail {
public:
    std::vector<SystemMail> sent;
    bool send_system_mail(const SystemMail& mail) override {
        sent.push_back(mail);
        return true;
    }
};

struct Fixture {
    test::TestWorld tw{{"s19_moderation"}};
    ICommands* commands = tw.world().services().get<ICommands>();
    IModeration* moderation = tw.world().services().get<IModeration>();
    std::shared_ptr<FakeAccounts> accounts = std::make_shared<FakeAccounts>(commands);
    std::vector<std::string> console;

    Fixture() {
        tw.world().services().provide<IAccounts>(accounts);
        if (auto* m = dynamic_cast<moderation::Moderation*>(commands)) {
            m->set_console_output([this](std::string_view line) { console.emplace_back(line); });
        }
    }

    // A character in the world with an account of the given level.
    Player& spawn(test::FakeClient& client, const std::string& name, std::uint32_t account, std::uint8_t level,
                  Position position = {}) {
        accounts->levels[account] = level;
        return tw.spawn_player(client, {.name = name, .position = position, .account_id = account});
    }

    // Runs a chat line as the client's character; returns {handled, output}.
    std::pair<bool, std::string> run(test::FakeClient& client, const std::string& line) {
        CommandContext context;
        context.session = &client.session();
        std::string output;
        const bool handled = commands->execute(line, context, output);
        return {handled, output};
    }

    const moderation::Ticket* ticket(std::uint32_t id) {
        auto* m = dynamic_cast<moderation::Moderation*>(commands);
        return m ? m->find_ticket(id) : nullptr;
    }
};

std::uint8_t first_u8(const Packet& packet) {
    ByteBuffer copy(std::span(packet.payload.data()));
    return copy.read_u8().value_or(0xFF);
}

std::string gm_result_text(const Packet& packet) {
    ByteBuffer copy(std::span(packet.payload.data()));
    copy.read_string();
    copy.read_u8();
    return copy.read_string().value_or("");
}

std::pair<std::uint8_t, std::uint32_t> ticket_result(test::FakeClient& client) {
    auto packet = client.expect(Opcode::SMSG_GMTICKET_RESULT);
    if (!packet) return {0xFF, 0};
    ByteBuffer copy(std::span(packet->payload.data()));
    const auto result = copy.read_u8().value_or(0xFF);
    return {result, copy.read_u32().value_or(0)};
}

void send_ticket(test::FakeClient& client, std::uint8_t category, const std::string& text) {
    client.send(Opcode::CMSG_GMTICKET_CREATE, [&](ByteBuffer& b) {
        b.write_u8(category);
        b.write_string(text);
    });
}

void send_report(test::FakeClient& client, const Player& target, std::uint8_t category) {
    client.send(Opcode::CMSG_REPORT_PLAYER, [&](ByteBuffer& b) {
        b.write_u64(target.guid().raw);
        b.write_u8(category);
        b.write_string("comentario");
    });
}

std::int64_t count(db::Database& db, const std::string& sql) {
    auto q = db.prepare(sql);
    return q.step() ? q.column_int(0) : -1;
}

}  // namespace

// ------------------------------------------------------------ registry ---

TF_TEST(s19_registry_player_lines_are_plain_chat) {
    Fixture f;
    auto client = f.tw.connect();
    f.spawn(client, "Aldara", 1, 0);
    auto [handled, output] = f.run(client, ".banear cuenta Bran insultos repetidos");
    TF_CHECK(!handled);  // R1: 14 delivers it as chat, nothing reveals the commands
    TF_CHECK(output.empty());
    TF_CHECK(f.accounts->audit.empty());
    TF_CHECK_EQ(client.count(Opcode::SMSG_GM_COMMAND_RESULT), 0u);
}

TF_TEST(s19_execute_without_permission_answers_unknown_and_audits_denied) {
    Fixture f;
    auto mod_client = f.tw.connect();
    f.spawn(mod_client, "Moderna", 10, 1);
    auto [handled, output] = f.run(mod_client, ".banear cuenta Bran insultos repetidos");
    TF_CHECK(handled);
    TF_CHECK_EQ(output, std::string("Comando desconocido."));
    auto [handled2, output2] = f.run(mod_client, ".noexiste");
    TF_CHECK(handled2);
    TF_CHECK_EQ(output2, output);  // R4: same answer as a command that does not exist
    TF_CHECK_EQ(f.accounts->audit.size(), 2u);
    if (!f.accounts->audit.empty()) {
        TF_CHECK(!f.accounts->audit[0].allowed);
        TF_CHECK_EQ(f.accounts->audit[0].permission, std::string("account.ban"));
    }
    // The caller (14) shows the output: 19 sends nothing itself for immediate answers.
    TF_CHECK_EQ(mod_client.count(Opcode::SMSG_GM_COMMAND_RESULT), 0u);
}

TF_TEST(s19_registry_other_system_command_and_aliases) {
    Fixture f;
    int runs = 0;
    f.commands->register_command("probar", "custom.permission", 2, "probar: de otro sistema",
                                 [&](CommandContext&) { ++runs; return std::string("hecho"); });
    auto gm = f.tw.connect();
    f.spawn(gm, "Gema", 20, 2);
    auto mod = f.tw.connect();
    f.spawn(mod, "Moderna", 10, 1);
    TF_CHECK_EQ(f.run(gm, ".probar").second, std::string("hecho"));
    TF_CHECK_EQ(f.run(mod, ".probar").second, std::string("Comando desconocido."));
    TF_CHECK_EQ(runs, 1);
    // Aliases from commands.json: .appear = .ir
    auto player = f.tw.connect();
    f.spawn(player, "Aldara", 1, 0, {0, 50.0f, 60.0f});
    f.run(gm, ".appear Aldara");
    TF_CHECK(f.tw.world().find_player_by_name("Gema")->position.x == 50.0f);
}

TF_TEST(s19_help_lists_only_allowed_commands) {
    Fixture f;
    auto mod = f.tw.connect();
    f.spawn(mod, "Moderna", 10, 1);
    const auto output = f.run(mod, ".ayuda").second;
    TF_CHECK(output.find(".silenciar") != std::string::npos);
    TF_CHECK(output.find(".banear cuenta") == std::string::npos);
    TF_CHECK(f.run(mod, ".help silenciar").second.find("silenciar <personaje>") != std::string::npos);
}

// ------------------------------------------------------------ commands ---

TF_TEST(s19_cmd_ir_tele_and_volver) {
    Fixture f;
    auto gm = f.tw.connect();
    auto& me = f.spawn(gm, "Moderna", 10, 1, {0, 1.0f, 1.0f});
    auto other = f.tw.connect();
    auto& aldara = f.spawn(other, "Aldara", 1, 0, {0, 30.0f, 40.0f});
    TF_CHECK_EQ(f.run(gm, ".ir Aldara").second, std::string("Estás junto a Aldara."));
    TF_CHECK(me.position.x == 30.0f && me.position.y == 40.0f);
    if (!f.accounts->audit.empty()) {
        TF_CHECK(f.accounts->audit.back().allowed);
        TF_CHECK_EQ(f.accounts->audit.back().guid, aldara.guid().counter());  // characters.guid
        TF_CHECK_EQ(f.accounts->audit.back().permission, std::string("character.teleport"));
    }
    f.run(gm, ".tele 2 100.5 200");
    TF_CHECK(me.position.map_id == 2u && me.position.x == 100.5f);
    f.run(gm, ".volver");
    TF_CHECK(me.position.map_id == 0u && me.position.x == 30.0f);
    TF_CHECK_EQ(f.run(gm, ".ir Nadie").second, std::string("Nadie no está conectado."));
}

// Dungeon copies (25) open and close: nobody goes to a map that is not there.
TF_TEST(s19_cmd_tele_to_a_place_by_its_key) {
    struct Town final : ITerrain {
        TerrainInfo at(std::uint32_t, float, float) const override { return {}; }
        bool is_walkable(std::uint32_t, float x, float) const override { return x != 70.0f; }  // the fountain
        std::uint64_t seed(std::uint32_t) const override { return 0; }
        std::optional<PointOfInterest> place(std::string_view key) const override {
            if (key != "town_20") return std::nullopt;
            PointOfInterest town;
            town.name = "Cantares";
            town.x = town.y = 60.0f;
            return town;
        }
        std::optional<Position> mark(std::string_view, std::string_view mark, std::uint32_t) const override {
            return mark == "plaza" ? std::optional(Position{0, 70.0f, 60.0f, Facing::south}) : std::nullopt;
        }
        std::optional<Position> find_walkable_near(std::uint32_t, float x, float y, float) const override {
            return Position{0, x + 1.0f, y, Facing::south};
        }
    };
    Fixture f;
    f.tw.world().services().provide<ITerrain>(std::make_shared<Town>());
    auto gm = f.tw.connect();
    auto& me = f.spawn(gm, "Moderna", 10, 1, {0, 1.0f, 1.0f});
    TF_CHECK_EQ(f.run(gm, ".tele town_20").second, std::string("Teletransportado a Cantares."));
    TF_CHECK(me.position.x == 71.0f && me.position.y == 60.0f);  // beside the fountain, not in it
    f.run(gm, ".tele town_99");
    TF_CHECK_EQ(me.position.x, 71.0f);
    f.run(gm, ".volver");
    TF_CHECK_EQ(me.position.x, 1.0f);
}
TF_TEST(s19_cmd_immortal_and_speed_only_for_the_staff) {
    Fixture f;
    auto gm = f.tw.connect();
    auto& me = f.spawn(gm, "Moderna", 10, 1);
    auto other = f.tw.connect();
    auto& aldara = f.spawn(other, "Aldara", 1, 0);
    f.run(gm, ".inmortal on");
    f.run(gm, ".velocidad 4");
    TF_CHECK(f.moderation->is_immortal(me) && f.moderation->speed_factor(me) == 4.0f);
    f.run(gm, ".velocidad 50");
    TF_CHECK_EQ(f.moderation->speed_factor(me), 4.0f);
    f.run(other, ".inmortal on");
    f.run(other, ".velocidad 4");
    TF_CHECK(!f.moderation->is_immortal(aldara) && f.moderation->speed_factor(aldara) == 1.0f);
    f.accounts->levels[10] = 0;  // it is not staff any more
    TF_CHECK(!f.moderation->is_immortal(me) && f.moderation->speed_factor(me) == 1.0f);
}
TF_TEST(s19_immortal_and_speed_are_what_the_others_apply) {
    test::TestWorld tw({"s03_stats", "s05_combat", "s19_moderation", "s21_movement"});
    TF_CHECK(tw.installed_ok());
    auto* commands = tw.world().services().get<ICommands>();
    auto accounts = std::make_shared<FakeAccounts>(commands);
    accounts->levels[10] = 1;
    tw.world().services().provide<IAccounts>(accounts);
    auto gm = tw.connect();
    auto other = tw.connect();
    Player& me = tw.spawn_player(gm, {.name = "Moderna", .account_id = 10});
    Player& enemy = tw.spawn_player(other, {.name = "Aldara", .account_id = 1});
    tw.tick();
    auto run = [&](const std::string& line) {
        CommandContext context;
        context.session = &gm.session();
        std::string output;
        commands->execute(line, context, output);
    };
    auto& stats = *tw.world().services().get<IUnitStats>();
    auto& combat = *tw.world().services().get<ICombat>();
    auto& movement = *tw.world().services().get<IMovement>();
    const auto health = stats.health(me);
    const auto speed = movement.speed(me);
    run(".inmortal on");
    run(".velocidad 4");
    combat.deal_damage(enemy, me, 5, DamageSchool::holy, 0, false, true);
    TF_CHECK_EQ(stats.health(me), health);
    TF_CHECK_EQ(movement.speed(me), speed * 4.0f);
    run(".inmortal off");
    combat.deal_damage(enemy, me, 5, DamageSchool::holy, 0, false, true);
    TF_CHECK_EQ(stats.health(me), health - 5);
}
TF_TEST(s19_cmd_tele_and_volver_only_to_a_dungeon_copy_that_is_open) {
    struct Maps final : ITerrain {
        std::map<std::uint32_t, StaticMap> open;
        TerrainInfo at(std::uint32_t, float, float) const override { return {}; }
        bool is_walkable(std::uint32_t, float, float) const override { return true; }
        std::uint64_t seed(std::uint32_t) const override { return 0; }
        const StaticMap* static_map(std::uint32_t map_id) const override {
            const auto it = open.find(map_id);
            return it == open.end() ? nullptr : &it->second;
        }
    };
    Fixture f;
    auto maps = std::make_shared<Maps>();
    f.tw.world().services().provide<ITerrain>(maps);
    auto gm = f.tw.connect();
    auto& me = f.spawn(gm, "Moderna", 10, 1, {0, 1.0f, 1.0f});

    TF_CHECK_EQ(f.run(gm, ".tele 64000 5 5").second, std::string("Ese mapa no existe ahora mismo."));
    TF_CHECK_EQ(me.position.map_id, 0u);

    maps->open[64000];
    f.run(gm, ".tele 64000 5 5");
    TF_CHECK_EQ(me.position.map_id, 64000u);
    f.run(gm, ".tele 0 9 9");
    maps->open.clear();  // it closes while they are away
    f.run(gm, ".volver");
    TF_CHECK(me.position.map_id == 0u && me.position.x == 9.0f);
}

TF_TEST(s19_cmd_traer_asks_the_player_first) {
    Fixture f;
    auto gm = f.tw.connect();
    auto& me = f.spawn(gm, "Gema", 20, 2, {0, 5.0f, 5.0f});
    auto other = f.tw.connect();
    auto& aldara = f.spawn(other, "Aldara", 1, 0, {0, 80.0f, 80.0f});
    f.run(gm, ".traer Aldara");
    TF_CHECK(other.expect(Opcode::SMSG_GM_SUMMON_REQUEST).has_value());
    TF_CHECK(aldara.position.x == 80.0f);  // R9: not moved without consent
    other.send(Opcode::CMSG_GM_SUMMON_RESPONSE, [](ByteBuffer& b) { b.write_u8(0); });
    f.tw.tick();
    TF_CHECK(aldara.position.x == 80.0f);
    f.run(gm, ".traer Aldara");
    other.send(Opcode::CMSG_GM_SUMMON_RESPONSE, [](ByteBuffer& b) { b.write_u8(1); });
    f.tw.tick();
    TF_CHECK(aldara.position.x == me.position.x && aldara.position.y == me.position.y);
    // Frozen players come without asking.
    aldara.position = {0, 90.0f, 90.0f};
    f.run(gm, ".congelar Aldara hablamos de tu conducta");
    TF_CHECK(f.moderation->is_frozen(aldara));
    TF_CHECK(other.expect(Opcode::SMSG_FROZEN_STATE).has_value());
    f.run(gm, ".traer Aldara");
    TF_CHECK(aldara.position.x == me.position.x);
    f.run(gm, ".descongelar Aldara");
    TF_CHECK(!f.moderation->is_frozen(aldara));
}

TF_TEST(s19_gm_mode_and_invisibility) {
    Fixture f;
    auto gm = f.tw.connect();
    auto& gema = f.spawn(gm, "Gema", 20, 2);
    auto other = f.tw.connect();
    auto& aldara = f.spawn(other, "Aldara", 1, 0);
    auto staff = f.tw.connect();
    auto& moderna = f.spawn(staff, "Moderna", 10, 1);
    TF_CHECK(!f.moderation->is_gm_mode(gema));
    f.run(gm, ".gm on");
    TF_CHECK(f.moderation->is_gm_mode(gema));
    f.run(gm, ".gm visible no");
    TF_CHECK(!f.moderation->can_see(aldara, gema));  // R17
    TF_CHECK(f.moderation->can_see(moderna, gema));
    f.run(gm, ".gm visible si");
    f.run(gm, ".gm off");
    TF_CHECK(f.moderation->can_see(aldara, gema));
    TF_CHECK(!f.moderation->is_gm_mode(gema));
    // A moderator cannot become invisible (level 2).
    TF_CHECK_EQ(f.run(staff, ".gm visible no").second, std::string("Comando desconocido."));
}

TF_TEST(s19_cmd_info_has_no_personal_data_and_announce_reaches_everyone) {
    Fixture f;
    auto gm = f.tw.connect();
    f.spawn(gm, "Gema", 20, 2);
    auto other = f.tw.connect();
    f.spawn(other, "Aldara", 1, 0);
    const auto info = f.run(gm, ".info Aldara").second;
    // The answer arrives as SMSG_GM_COMMAND_RESULT (deferred path).
    auto packet = gm.expect(Opcode::SMSG_GM_COMMAND_RESULT);
    TF_CHECK(packet.has_value());
    if (packet) {
        const auto text = gm_result_text(*packet);
        TF_CHECK(text.find("Aldara") != std::string::npos);
        TF_CHECK(text.find("@") == std::string::npos);
        TF_CHECK(text.find("tester") == std::string::npos);
    }
    f.run(gm, ".anunciar Reinicio en 5 minutos");
    auto announce = other.expect(Opcode::SMSG_GM_MESSAGE);
    TF_CHECK(announce.has_value());
    if (announce) TF_CHECK_EQ(first_u8(*announce), 0);  // GM_MESSAGE_ANNOUNCEMENT
}

TF_TEST(s19_give_item_and_money_use_the_system_mail) {
    Fixture f;
    auto mail = std::make_shared<FakeMail>();
    f.tw.world().services().provide<IMail>(mail);
    auto admin = f.tw.connect();
    f.spawn(admin, "Admina", 30, 3);
    auto gm = f.tw.connect();
    f.spawn(gm, "Gema", 20, 2);
    auto other = f.tw.connect();
    auto& aldara = f.spawn(other, "Aldara", 1, 0);
    f.run(admin, ".dar objeto Aldara 25 2 compensación por un error");
    TF_CHECK_EQ(mail->sent.size(), 1u);
    if (!mail->sent.empty()) {
        TF_CHECK(mail->sent[0].receiver == aldara.guid());
        TF_CHECK_EQ(mail->sent[0].items.size(), 1u);
        TF_CHECK(mail->sent[0].correlation_id != 0u);  // R7: traceable to the audit
    }
    if (!f.accounts->audit.empty()) TF_CHECK(f.accounts->audit.back().detail.find("action_id=") != std::string::npos);
    f.run(admin, ".dar moneda Aldara 500 compensación por un error");
    TF_CHECK_EQ(mail->sent.size(), 2u);
    if (mail->sent.size() == 2) TF_CHECK_EQ(mail->sent[1].money, 500u);
    TF_CHECK_EQ(f.run(admin, ".dar moneda Aldara 500 corto").second,
                std::string("Falta el motivo: escribe al menos 10 caracteres."));  // R6
    TF_CHECK_EQ(f.run(gm, ".dar objeto Aldara 25 2 compensación por un error").second, std::string("Comando desconocido."));
    TF_CHECK_EQ(mail->sent.size(), 2u);
}

// ------------------------------------------------------------ sanctions ---

TF_TEST(s19_sanction_mute_goes_through_01_and_needs_a_reason) {
    Fixture f;
    auto mod = f.tw.connect();
    f.spawn(mod, "Moderna", 10, 1);
    auto other = f.tw.connect();
    f.spawn(other, "Aldara", 1, 0);
    auto [handled, output] = f.run(mod, ".silenciar Aldara 60 corto");
    TF_CHECK(handled);
    TF_CHECK_EQ(output, std::string("Falta el motivo: escribe al menos 10 caracteres."));
    TF_CHECK(f.accounts->sanctions.empty());
    f.run(mod, ".silenciar Aldara 60 insultos en el chat general");
    TF_CHECK_EQ(f.accounts->sanctions.size(), 1u);
    if (!f.accounts->sanctions.empty()) {
        const auto& s = f.accounts->sanctions[0];
        TF_CHECK(s.kind == SanctionKind::mute);
        TF_CHECK_EQ(s.duration_seconds, 3600);
        TF_CHECK_EQ(s.actor_account_id, 10u);
        TF_CHECK_EQ(s.target_account_id, 1u);
        TF_CHECK_EQ(s.player_reason, std::string("insultos en el chat general"));
    }
    auto notice = other.expect(Opcode::SMSG_SANCTION_NOTICE);
    TF_CHECK(notice.has_value());
    if (notice) TF_CHECK_EQ(first_u8(*notice), 1);  // SANCTION_MUTE
    f.run(mod, ".desilenciar Aldara");
    TF_CHECK_EQ(f.accounts->unmuted.size(), 1u);
}

TF_TEST(s19_sanction_on_offline_character_and_suspension) {
    Fixture f;
    auto mod = f.tw.connect();
    f.spawn(mod, "Moderna", 10, 1);
    f.tw.characters_db().exec(
        "INSERT INTO characters (account_id, name, race_id, class_id, created_at) VALUES (7, 'Bran', 1, 1, 0)");
    f.run(mod, ".suspender Bran 3d trampas con programas externos");
    TF_CHECK_EQ(f.accounts->sanctions.size(), 1u);
    if (!f.accounts->sanctions.empty()) {
        TF_CHECK(f.accounts->sanctions[0].kind == SanctionKind::suspension);
        TF_CHECK_EQ(f.accounts->sanctions[0].duration_seconds, 3 * 86400);
        TF_CHECK_EQ(f.accounts->sanctions[0].target_account_id, 7u);
    }
    f.run(mod, ".suspender Nadie 3d trampas con programas externos");
    TF_CHECK_EQ(f.accounts->sanctions.size(), 1u);
}

TF_TEST(s19_sanction_cannot_target_equal_or_higher_level) {
    Fixture f;
    auto gm = f.tw.connect();
    f.spawn(gm, "Gema", 20, 2);
    auto gm2 = f.tw.connect();
    f.spawn(gm2, "Gorka", 21, 2);
    TF_CHECK_EQ(f.run(gm, ".expulsar Gorka no me cae nada bien").second,
                std::string("No puedes actuar sobre una cuenta de tu nivel o superior."));  // R5
    TF_CHECK(f.accounts->kicked.empty());
    f.run(gm, ".silenciar Gorka 60 no me cae nada bien");
    TF_CHECK(f.accounts->sanctions.empty());
    // .ir is the exception.
    TF_CHECK_EQ(f.run(gm, ".ir Gorka").second, std::string("Estás junto a Gorka."));
}

TF_TEST(s19_sanction_kick_ban_and_unban) {
    Fixture f;
    auto gm = f.tw.connect();
    f.spawn(gm, "Gema", 20, 2);
    auto other = f.tw.connect();
    f.spawn(other, "Aldara", 1, 0);
    f.run(gm, ".expulsar Aldara spam de enlaces en el chat");
    TF_CHECK_EQ(f.accounts->kicked.size(), 1u);
    auto notice = other.expect(Opcode::SMSG_SANCTION_NOTICE);
    TF_CHECK(notice && first_u8(*notice) == 4);  // SANCTION_KICK, with the reason for the player
    f.run(gm, ".banear cuenta Aldara bots de recolección confirmados");
    TF_CHECK_EQ(f.accounts->sanctions.size(), 1u);
    if (!f.accounts->sanctions.empty()) {
        TF_CHECK(f.accounts->sanctions[0].kind == SanctionKind::ban);
        TF_CHECK_EQ(f.accounts->sanctions[0].duration_seconds, 0);
    }
    f.run(gm, ".desbanear Aldara");
    TF_CHECK_EQ(f.accounts->lifted.size(), 1u);
}

TF_TEST(s19_warning_is_recorded_and_the_ladder_proposes_the_next_step) {
    Fixture f;
    auto mod = f.tw.connect();
    f.spawn(mod, "Moderna", 10, 1);
    auto other = f.tw.connect();
    f.spawn(other, "Aldara", 1, 0);
    f.run(mod, ".avisar Aldara lenguaje ofensivo en el chat");
    TF_CHECK_EQ(count(f.tw.auth_db(), "SELECT COUNT(*) FROM account_warning WHERE account_id = 1"), 1);
    TF_CHECK(other.expect(Opcode::SMSG_SANCTION_NOTICE).has_value());
    mod.take_received();
    f.run(mod, ".sanciones Aldara");
    auto packet = mod.expect(Opcode::SMSG_GM_COMMAND_RESULT);
    TF_CHECK(packet.has_value());
    if (packet) {
        const auto text = gm_result_text(*packet);
        TF_CHECK(text.find("1 avisos") != std::string::npos);
        TF_CHECK(text.find("silencio de 1 hora") != std::string::npos);  // step 2 after one warning
    }
}

TF_TEST(s19_console_runs_commands_without_dot_as_actor_0) {
    Fixture f;
    auto other = f.tw.connect();
    f.spawn(other, "Aldara", 1, 0);
    console_input().push("banear cuenta Aldara orden de la administración");
    f.tw.tick();
    TF_CHECK_EQ(f.accounts->sanctions.size(), 1u);
    if (!f.accounts->sanctions.empty()) TF_CHECK_EQ(f.accounts->sanctions[0].actor_account_id, 0u);  // R11
    TF_CHECK(!f.accounts->audit.empty());
    if (!f.accounts->audit.empty()) TF_CHECK_EQ(f.accounts->audit.back().actor, 0u);
    TF_CHECK(!f.console.empty());
}

// ---------------------------------------------------------------- audit ---

TF_TEST(s19_audit_without_01_writes_gm_action_log_and_it_is_append_only) {
    test::TestWorld tw({"s19_moderation"});
    auto* commands = tw.world().services().get<ICommands>();
    auto gm = tw.connect();
    tw.spawn_player(gm, {.name = "Gema", .account_id = 20});
    gm.session().set_access_level(2);  // the core's copy of account.access_level
    CommandContext context;
    context.session = &gm.session();
    std::string output;
    TF_CHECK(commands->execute(".gm on", context, output));
    TF_CHECK(commands->execute(".dar objeto Gema 1 1 me lo regalo a mí", context, output));  // level 3: denied
    TF_CHECK_EQ(count(tw.auth_db(), "SELECT COUNT(*) FROM gm_action_log WHERE actor_account_id = 20 AND allowed = 1"), 1);
    TF_CHECK_EQ(count(tw.auth_db(), "SELECT COUNT(*) FROM gm_action_log WHERE actor_account_id = 20 AND allowed = 0"), 1);
    bool update_rejected = false, delete_rejected = false;
    try {
        tw.auth_db().exec("UPDATE gm_action_log SET allowed = 1");
    } catch (const db::DbError&) {
        update_rejected = true;
    }
    try {
        tw.auth_db().exec("DELETE FROM gm_action_log");
    } catch (const db::DbError&) {
        delete_rejected = true;
    }
    TF_CHECK(update_rejected);  // R34
    TF_CHECK(delete_rejected);
    TF_CHECK_EQ(count(tw.auth_db(), "SELECT COUNT(*) FROM gm_action_log"), 2);
}

// -------------------------------------------------------------- tickets ---

TF_TEST(s19_ticket_create_limits_and_gm_flow) {
    Fixture f;
    auto player = f.tw.connect();
    f.spawn(player, "Aldara", 1, 0, {0, 12.0f, 13.0f});
    send_ticket(player, 0, "corto");
    f.tw.tick();
    TF_CHECK_EQ(ticket_result(player).first, 3);  // GMTICKET_INVALID_TEXT
    send_ticket(player, 7, "Estoy atascado en una roca");
    f.tw.tick();
    TF_CHECK_EQ(ticket_result(player).first, 4);  // AUTO_REPORT is server-only
    send_ticket(player, 0, "Estoy atascado en una roca");
    f.tw.tick();
    const auto [ok, id] = ticket_result(player);
    TF_CHECK_EQ(ok, 0);
    TF_CHECK(id != 0u);
    if (const auto* t = f.ticket(id)) TF_CHECK(t->position.x == 12.0f);  // R18
    send_ticket(player, 0, "Otro ticket más, por favor");
    f.tw.tick();
    TF_CHECK_EQ(ticket_result(player).first, 1);  // GMTICKET_ALREADY_OPEN (R19)
    TF_CHECK_EQ(count(f.tw.characters_db(), "SELECT COUNT(*) FROM gm_ticket"), 1);

    player.send(Opcode::CMSG_GMTICKET_GET);
    f.tw.tick();
    auto status = player.expect(Opcode::SMSG_GMTICKET_STATUS);
    TF_CHECK(status && first_u8(*status) == 1);

    auto gm = f.tw.connect();
    f.spawn(gm, "Moderna", 10, 1);
    TF_CHECK(f.run(gm, ".ticket lista").second.find("#" + std::to_string(id)) != std::string::npos);
    TF_CHECK(f.run(gm, ".ticket ver " + std::to_string(id)).second.find("atascado en una roca") != std::string::npos);
    f.run(gm, ".ticket asignar " + std::to_string(id));
    f.run(gm, ".ticket comentar " + std::to_string(id) + " parece un fallo del mapa");
    f.run(gm, ".ticket responder " + std::to_string(id) + " Te hemos movido a la posada.");
    auto response = player.expect(Opcode::SMSG_GMTICKET_RESPONSE);
    TF_CHECK(response.has_value());
    if (response) {
        ByteBuffer copy(std::span(response->payload.data()));
        TF_CHECK_EQ(copy.read_u32().value_or(0), id);
        TF_CHECK_EQ(copy.read_string().value_or(""), std::string("Te hemos movido a la posada."));
    }
    // R22: need more help reopens it.
    player.send(Opcode::CMSG_GMTICKET_NEED_MORE_HELP, [&](ByteBuffer& b) { b.write_u32(id); });
    f.tw.tick();
    TF_CHECK_EQ(ticket_result(player).first, 0);
    if (const auto* t = f.ticket(id)) TF_CHECK(t->status == moderation::TicketStatus::open);
    f.run(gm, ".ticket cerrar " + std::to_string(id));
    TF_CHECK(f.ticket(id) == nullptr);  // closed and delivered: out of memory
    TF_CHECK_EQ(count(f.tw.characters_db(), "SELECT status FROM gm_ticket"), 4);
    // Every status change is audited (R21).
    int ticket_rows = 0;
    for (const auto& row : f.accounts->audit) ticket_rows += row.permission == "ticket.manage" ? 1 : 0;
    TF_CHECK(ticket_rows >= 4);
}

TF_TEST(s19_ticket_daily_limit_per_account) {
    Fixture f;
    auto player = f.tw.connect();
    f.spawn(player, "Aldara", 1, 0);
    for (int i = 0; i < 3; ++i) {
        send_ticket(player, 6, "Necesito ayuda con algo");
        f.tw.tick();
        TF_CHECK_EQ(ticket_result(player).first, 0);
        player.send(Opcode::CMSG_GMTICKET_DELETE);
        f.tw.tick();
        TF_CHECK_EQ(ticket_result(player).first, 0);
    }
    send_ticket(player, 6, "Necesito ayuda con algo");
    f.tw.tick();
    TF_CHECK_EQ(ticket_result(player).first, 2);  // GMTICKET_DAILY_LIMIT (R19)
}

TF_TEST(s19_ticket_response_is_delivered_when_the_player_connects) {
    Fixture f;
    auto player = f.tw.connect();
    auto& aldara = f.spawn(player, "Aldara", 1, 0);
    const auto guid = aldara.guid();
    send_ticket(player, 1, "He encontrado un error grave");
    f.tw.tick();
    const auto id = ticket_result(player).second;
    f.tw.world().remove_player(guid);  // logs out
    auto gm = f.tw.connect();
    f.spawn(gm, "Moderna", 10, 1);
    f.run(gm, ".ticket responder " + std::to_string(id) + " Gracias, ya está arreglado.");
    TF_CHECK_EQ(player.count(Opcode::SMSG_GMTICKET_RESPONSE), 0u);
    auto back = std::make_unique<Player>(guid);
    back->session_id = player.session().id();
    back->account_id = 1;
    back->name = "Aldara";
    f.tw.world().add_player(std::move(back));
    f.tw.world().events().publish(PlayerEnteredWorld{guid, false});
    TF_CHECK_EQ(player.count(Opcode::SMSG_GMTICKET_RESPONSE), 1u);
}

// ------------------------------------------------- child safety, reports ---

TF_TEST(s19_child_safety_ticket_has_top_priority_and_alerts_admins) {
    Fixture f;
    auto admin = f.tw.connect();
    f.spawn(admin, "Admina", 30, 3);
    auto mod = f.tw.connect();
    f.spawn(mod, "Moderna", 10, 1);
    auto player = f.tw.connect();
    f.spawn(player, "Aldara", 1, 0);
    send_ticket(player, 6, "Una duda sobre las profesiones");
    f.tw.tick();
    auto other = f.tw.connect();
    f.spawn(other, "Bran", 2, 0);
    send_ticket(other, 5, "Un adulto me pide fotos por susurro");
    f.tw.tick();
    const auto id = ticket_result(other).second;
    const auto* t = f.ticket(id);
    TF_CHECK(t != nullptr);
    if (t) TF_CHECK_EQ(static_cast<int>(t->priority), 255);
    auto alert = admin.expect(Opcode::SMSG_GM_MESSAGE);
    TF_CHECK(alert && first_u8(*alert) == 2);  // GM_MESSAGE_STAFF_ALERT
    TF_CHECK_EQ(mod.count(Opcode::SMSG_GM_MESSAGE), 0u);  // only administrators
    // First in the queue despite being newer (R26).
    const auto list = f.run(mod, ".ticket lista").second;
    TF_CHECK(list.find("#" + std::to_string(id)) < list.find("[otro]"));
    // Still unassigned after 15 minutes: a second alert.
    f.tw.advance(std::chrono::minutes(15) + std::chrono::seconds(1), std::chrono::seconds(1));
    TF_CHECK(admin.expect(Opcode::SMSG_GM_MESSAGE).has_value());
    // Closing keeps the evidence 90 days.
    f.run(admin, ".ticket cerrar " + std::to_string(id));
    TF_CHECK(count(f.tw.characters_db(), "SELECT hold_evidence_until - closed_at FROM gm_ticket WHERE category = 'peligro_para_menor'") ==
             90 * 86400);
}

TF_TEST(s19_report_player_limits_and_child_safety) {
    Fixture f;
    auto admin = f.tw.connect();
    f.spawn(admin, "Admina", 30, 3);
    auto reporter = f.tw.connect();
    auto& me = f.spawn(reporter, "Aldara", 1, 0);
    auto bad = f.tw.connect();
    auto& bran = f.spawn(bad, "Bran", 2, 0);
    send_report(reporter, me, 1);
    f.tw.tick();
    auto r = reporter.expect(Opcode::SMSG_REPORT_RESULT);
    TF_CHECK(r && first_u8(*r) == 1);  // REPORT_INVALID_TARGET (yourself)
    send_report(reporter, bran, 1);
    f.tw.tick();
    r = reporter.expect(Opcode::SMSG_REPORT_RESULT);
    TF_CHECK(r && first_u8(*r) == 0);
    send_report(reporter, bran, 1);
    f.tw.tick();
    r = reporter.expect(Opcode::SMSG_REPORT_RESULT);
    TF_CHECK(r && first_u8(*r) == 2);  // REPORT_ALREADY_REPORTED
    TF_CHECK_EQ(count(f.tw.characters_db(), "SELECT COUNT(*) FROM player_report"), 1);

    // Child safety report: a top-priority system ticket and the admins alerted.
    auto other = f.tw.connect();
    auto& carla = f.spawn(other, "Carla", 3, 0);
    send_report(reporter, carla, 4);
    f.tw.tick();
    TF_CHECK_EQ(count(f.tw.characters_db(), "SELECT COUNT(*) FROM gm_ticket WHERE category = 'peligro_para_menor' AND priority = 255"), 1);
    TF_CHECK(admin.expect(Opcode::SMSG_GM_MESSAGE).has_value());
    TF_CHECK(f.run(admin, ".reportes Bran").second.empty());  // deferred answer
    auto list = admin.expect(Opcode::SMSG_GM_COMMAND_RESULT);
    while (list && gm_result_text(*list).find("reportado") == std::string::npos) list = admin.expect(Opcode::SMSG_GM_COMMAND_RESULT);
    TF_CHECK(list.has_value());
    if (list) TF_CHECK(gm_result_text(*list).find("Bran reportado por Aldara") != std::string::npos);

    // 10 reports per hour (R38 of 14 applied to 19's reports too).
    for (int i = 0; i < 9; ++i) {
        auto c = f.tw.connect();
        auto& target = f.spawn(c, "Objetivo" + std::string(1, static_cast<char>('a' + i)), 100u + i, 0);
        send_report(reporter, target, 5);
    }
    f.tw.tick();
    reporter.take_received();
    auto last = f.tw.connect();
    auto& extra = f.spawn(last, "Ultimo", 200, 0);
    send_report(reporter, extra, 5);
    f.tw.tick();
    r = reporter.expect(Opcode::SMSG_REPORT_RESULT);
    TF_CHECK(r && first_u8(*r) == 3);  // REPORT_THROTTLED
}

TF_TEST(s19_pvp_kill_trade_becomes_a_moderation_alert) {
    Fixture f;
    auto mod = f.tw.connect();
    f.spawn(mod, "Moderna", 10, 1);
    auto a = f.tw.connect();
    auto& aldara = f.spawn(a, "Aldara", 1, 0);
    auto b = f.tw.connect();
    auto& bran = f.spawn(b, "Bran", 2, 0);
    f.tw.world().events().publish(PvpKillTradeSuspected{aldara.guid(), bran.guid(), 12});
    f.tw.world().events().publish(PvpKillTradeSuspected{bran.guid(), aldara.guid(), 13});  // same pair: once a day
    TF_CHECK_EQ(count(f.tw.characters_db(), "SELECT COUNT(*) FROM gm_ticket WHERE category = 'trampas' AND opened_by_system = 1"), 1);
    TF_CHECK_EQ(mod.count(Opcode::SMSG_GM_MESSAGE), 1u);
}

TF_TEST(s19_logs_never_contain_ticket_text_or_reason) {
    std::ostringstream captured;
    log::init("tests", log::Level::debug, &captured);
    {
        Fixture f;
        auto player = f.tw.connect();
        f.spawn(player, "Aldara", 1, 0);
        send_ticket(player, 2, "Texto secreto del ticket XYZZY");
        f.tw.tick();
        auto mod = f.tw.connect();
        f.spawn(mod, "Moderna", 10, 1);
        f.run(mod, ".silenciar Aldara 60 motivo secreto PLUGH");
    }
    static std::ostringstream sink;
    log::init("tests", log::Level::debug, &sink);
    const auto logs = captured.str();
    TF_CHECK(logs.find("gm.command") != std::string::npos);
    TF_CHECK(logs.find("ticket.created") != std::string::npos);
    TF_CHECK(logs.find("XYZZY") == std::string::npos);
    TF_CHECK(logs.find("PLUGH") == std::string::npos);
    TF_CHECK(logs.find("Aldara") == std::string::npos);
}

TF_TEST(s19_gm_state_is_saved_and_loaded) {
    Fixture f;
    auto gm = f.tw.connect();
    auto& gema = f.spawn(gm, "Gema", 20, 2);
    f.run(gm, ".gm on");
    f.run(gm, ".gm visible no");
    f.tw.world().characters().save(gema);
    TF_CHECK_EQ(count(f.tw.characters_db(), "SELECT gm_mode + 10 * (1 - gm_visible) FROM character_gm_state"), 11);
    const auto guid = gema.guid();
    bool loaded = false;
    f.tw.world().characters().load(guid, [&](bool ok, std::vector<CharacterPart::Apply> applies) {
        Player copy(guid);
        for (auto& apply : applies) apply(copy);
        const auto* state = copy.get<moderation::GmState>();
        loaded = ok && state && state->gm_mode && !state->visible;
    });
    f.tw.characters_db();  // synchronous worker in tests
    TF_CHECK(loaded);
}
