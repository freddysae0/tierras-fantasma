// System 01 in the worldserver: ticket checks with bans, suspensions and the
// realm level (R26), one session per account (R29), the 10 s timeout (R25)
// and the sanctions other systems call through IAccounts (R31-R39).
#include "auth/account_store.hpp"
#include "common/crypto.hpp"
#include "game/core/contracts/s01_accounts.hpp"
#include "game/core/game_events.hpp"
#include "tests/support/test_world.hpp"
#include "tests/tf_test.hpp"

#include <optional>

using namespace tf;

namespace {

namespace store = auth::store;

std::int64_t account_id(test::TestWorld& tw, const std::string& username) {
    auto stmt = tw.auth_db().prepare("SELECT id FROM account WHERE username = ?1");
    stmt.bind(1, username);
    return stmt.step() ? stmt.column_int(0) : 0;
}

ByteBuffer copy_of(const Packet& packet) { return ByteBuffer(std::span(packet.payload.data())); }

// Sends CMSG_AUTH_SESSION with a fresh ticket of `username` and returns the result.
std::optional<AuthResult> enter(test::TestWorld& tw, test::FakeClient& client, const std::string& username,
                                std::uint8_t* access_level = nullptr) {
    const auto ticket = tw.make_ticket(username);
    client.send(Opcode::CMSG_AUTH_SESSION, [&](ByteBuffer& b) {
        b.write_bytes(crypto::from_hex(ticket).value_or(crypto::Bytes{}));
        b.write_u32(kProtocolVersion);
    });
    tw.tick();
    auto reply = client.expect(Opcode::SMSG_AUTH_RESPONSE);
    if (!reply) return std::nullopt;
    auto payload = copy_of(*reply);
    const auto result = static_cast<AuthResult>(payload.read_u8().value_or(0xFF));
    if (access_level) *access_level = payload.read_u8().value_or(0xFF);
    return result;
}

std::optional<SessionCloseReason> close_reason(test::FakeClient& client) {
    auto packet = client.expect(Opcode::SMSG_SESSION_CLOSED);
    if (!packet) return std::nullopt;
    return static_cast<SessionCloseReason>(copy_of(*packet).read_u8().value_or(0xFF));
}

std::int64_t count(test::TestWorld& tw, const std::string& sql) {
    auto stmt = tw.auth_db().prepare(sql);
    stmt.step();
    return stmt.column_int(0);
}

}  // namespace

TF_TEST(s01_banned_and_suspended_accounts_cannot_enter_the_realm) {
    test::TestWorld tw({"s01_accounts"});
    tw.make_ticket("aldara");
    tw.make_ticket("bran");
    const auto now = db::unix_now();
    store::add_ban(tw.auth_db(), {account_id(tw, "aldara"), store::BanKind::ban, 0, 0, "Trampas", ""}, now);
    store::add_ban(tw.auth_db(), {account_id(tw, "bran"), store::BanKind::suspension, now + 3600, 0, "Spam", ""}, now);

    auto banned = tw.connect();
    TF_CHECK(enter(tw, banned, "aldara") == AuthResult::AUTH_BANNED);
    TF_CHECK(banned.session().close_requested());
    TF_CHECK(banned.session().state() == SessionState::unauthenticated);

    auto suspended = tw.connect();
    TF_CHECK(enter(tw, suspended, "bran") == AuthResult::AUTH_SUSPENDED);

    // An expired suspension does not count.
    tw.make_ticket("cora");
    store::add_ban(tw.auth_db(), {account_id(tw, "cora"), store::BanKind::suspension, now - 1, 0, "Spam", ""}, now - 7200);
    auto expired = tw.connect();
    TF_CHECK(enter(tw, expired, "cora") == AuthResult::AUTH_OK);
}

TF_TEST(s01_closed_realm_needs_the_access_level) {
    test::TestWorld tw({"s01_accounts"});
    tw.auth_db().exec("UPDATE realmlist SET allowed_access_level = 2 WHERE id = 1");
    tw.make_ticket("aldara");
    auto player = tw.connect();
    TF_CHECK(enter(tw, player, "aldara") == AuthResult::AUTH_UNAVAILABLE);

    store::set_access_level(tw.auth_db(), account_id(tw, "aldara"), 1, 2, 0, db::unix_now());
    auto gm = tw.connect();
    std::uint8_t level = 0;
    TF_CHECK(enter(tw, gm, "aldara", &level) == AuthResult::AUTH_OK);
    TF_CHECK_EQ(level, 2);
    auto* accounts = tw.world().services().get<IAccounts>();
    TF_CHECK(accounts && accounts->has_permission(static_cast<std::uint32_t>(account_id(tw, "aldara")), "account.ban"));
}

TF_TEST(s01_duplicate_login_closes_the_old_session) {
    test::TestWorld tw({"s01_accounts"});
    auto first = tw.connect();
    TF_CHECK(enter(tw, first, "aldara") == AuthResult::AUTH_OK);
    auto second = tw.connect();
    TF_CHECK(enter(tw, second, "aldara") == AuthResult::AUTH_OK);

    TF_CHECK(close_reason(first) == SessionCloseReason::DUPLICATE_LOGIN);
    TF_CHECK(first.session().close_requested());
    TF_CHECK(!second.session().close_requested());
    TF_CHECK_EQ(second.count(Opcode::SMSG_SESSION_CLOSED), 0u);

    // Another account is not affected.
    auto other = tw.connect();
    TF_CHECK(enter(tw, other, "bran") == AuthResult::AUTH_OK);
    TF_CHECK(!second.session().close_requested());
}

TF_TEST(s01_connection_without_auth_session_is_closed_after_10_seconds) {
    test::TestWorld tw({"s01_accounts"});
    auto idle = tw.connect();
    auto quick = tw.connect();
    TF_CHECK(enter(tw, quick, "aldara") == AuthResult::AUTH_OK);
    tw.advance(std::chrono::milliseconds(9'900));
    TF_CHECK(!idle.session().close_requested());
    tw.advance(std::chrono::milliseconds(200));
    TF_CHECK(idle.session().close_requested());
    TF_CHECK(close_reason(idle) == SessionCloseReason::IDLE);
    TF_CHECK(!quick.session().close_requested());
}

TF_TEST(s01_gm_bans_an_online_player_and_it_is_kicked_and_audited) {
    test::TestWorld tw({"s01_accounts"});
    int sanctioned = 0;
    tw.world().events().subscribe<AccountSanctioned>([&](const AccountSanctioned&) { ++sanctioned; });
    tw.make_ticket("gm_uno");
    store::set_access_level(tw.auth_db(), account_id(tw, "gm_uno"), -1, 2, 0, db::unix_now());
    auto gm = tw.connect();
    TF_CHECK(enter(tw, gm, "gm_uno") == AuthResult::AUTH_OK);
    auto target = tw.connect();
    TF_CHECK(enter(tw, target, "aldara") == AuthResult::AUTH_OK);

    auto* accounts = tw.world().services().get<IAccounts>();
    TF_CHECK(accounts != nullptr);
    if (!accounts) return;
    const auto gm_id = static_cast<std::uint32_t>(account_id(tw, "gm_uno"));
    const auto target_id = static_cast<std::uint32_t>(account_id(tw, "aldara"));

    std::optional<SanctionResult> result;
    accounts->sanction({gm_id, target_id, SanctionKind::ban, 0, "Trampas", "bot de recolección"},
                       [&](SanctionResult r) { result = r; });
    tw.tick();
    TF_CHECK(result == SanctionResult::ok);
    TF_CHECK(close_reason(target) == SessionCloseReason::BANNED);
    TF_CHECK(target.session().close_requested());
    TF_CHECK_EQ(sanctioned, 1);
    TF_CHECK_EQ(count(tw, "SELECT COUNT(*) FROM account_ban WHERE kind = 2 AND active = 1 AND player_reason = 'Trampas'"), 1);
    TF_CHECK_EQ(count(tw, "SELECT COUNT(*) FROM gm_action_log WHERE permission = 'account.ban' AND allowed = 1"), 1);

    // A temporary ban is not a ban (use a suspension), and limits apply.
    accounts->sanction({gm_id, target_id, SanctionKind::ban, 3600, "x", ""}, [&](SanctionResult r) { result = r; });
    TF_CHECK(result == SanctionResult::invalid_duration);
    accounts->sanction({gm_id, target_id, SanctionKind::suspension, 91 * 24 * 3600, "x", ""}, [&](SanctionResult r) { result = r; });
    TF_CHECK(result == SanctionResult::invalid_duration);

    // A banned account cannot come back.
    auto again = tw.connect();
    TF_CHECK(enter(tw, again, "aldara") == AuthResult::AUTH_BANNED);
}

TF_TEST(s01_moderator_cannot_ban_and_the_denial_is_audited) {
    test::TestWorld tw({"s01_accounts"});
    tw.make_ticket("mod_uno");
    store::set_access_level(tw.auth_db(), account_id(tw, "mod_uno"), -1, 1, 0, db::unix_now());
    auto mod = tw.connect();
    TF_CHECK(enter(tw, mod, "mod_uno") == AuthResult::AUTH_OK);
    auto target = tw.connect();
    TF_CHECK(enter(tw, target, "aldara") == AuthResult::AUTH_OK);
    auto* accounts = tw.world().services().get<IAccounts>();
    if (!accounts) return;
    const auto mod_id = static_cast<std::uint32_t>(account_id(tw, "mod_uno"));
    const auto target_id = static_cast<std::uint32_t>(account_id(tw, "aldara"));

    std::optional<SanctionResult> result;
    accounts->sanction({mod_id, target_id, SanctionKind::ban, 0, "x", ""}, [&](SanctionResult r) { result = r; });
    tw.tick();
    TF_CHECK(result == SanctionResult::denied);
    TF_CHECK(!target.session().close_requested());
    TF_CHECK_EQ(count(tw, "SELECT COUNT(*) FROM gm_action_log WHERE permission = 'account.ban' AND allowed = 0"), 1);

    // A moderator may suspend and mute.
    accounts->sanction({mod_id, target_id, SanctionKind::mute, 600, "Insultos", ""}, [&](SanctionResult r) { result = r; });
    tw.tick();
    TF_CHECK(result == SanctionResult::ok);
    TF_CHECK(accounts->is_muted(target_id));
    TF_CHECK(!target.session().close_requested());  // a mute does not stop playing
    accounts->sanction({mod_id, target_id, SanctionKind::suspension, 3 * 24 * 3600, "Insultos", ""}, [&](SanctionResult r) { result = r; });
    tw.tick();
    TF_CHECK(result == SanctionResult::ok);
    TF_CHECK(close_reason(target) == SessionCloseReason::SUSPENDED);
    // Nobody sanctions someone of their own level.
    tw.make_ticket("mod_dos");
    store::set_access_level(tw.auth_db(), account_id(tw, "mod_dos"), -1, 1, 0, db::unix_now());
    accounts->sanction({mod_id, static_cast<std::uint32_t>(account_id(tw, "mod_dos")), SanctionKind::mute, 600, "x", ""},
                       [&](SanctionResult r) { result = r; });
    tw.tick();
    TF_CHECK(result == SanctionResult::denied);
}

TF_TEST(s01_permission_override_denies_even_with_the_level) {
    test::TestWorld tw({"s01_accounts"});
    tw.make_ticket("gm_uno");
    const auto gm_id = account_id(tw, "gm_uno");
    store::set_access_level(tw.auth_db(), gm_id, -1, 2, 0, db::unix_now());
    store::set_permission_override(tw.auth_db(), gm_id, -1, "account.mute", false, 0, db::unix_now());
    auto gm = tw.connect();
    TF_CHECK(enter(tw, gm, "gm_uno") == AuthResult::AUTH_OK);
    auto target = tw.connect();
    TF_CHECK(enter(tw, target, "aldara") == AuthResult::AUTH_OK);
    auto* accounts = tw.world().services().get<IAccounts>();
    if (!accounts) return;
    std::optional<SanctionResult> result;
    accounts->sanction({static_cast<std::uint32_t>(gm_id), static_cast<std::uint32_t>(account_id(tw, "aldara")), SanctionKind::mute, 600, "x", ""},
                       [&](SanctionResult r) { result = r; });
    tw.tick();
    TF_CHECK(result == SanctionResult::denied);
}

TF_TEST(s01_access_levels_follow_r38) {
    test::TestWorld tw({"s01_accounts"});
    tw.make_ticket("admin_1");
    tw.make_ticket("gm_uno");
    tw.make_ticket("aldara");
    const auto admin = static_cast<std::uint32_t>(account_id(tw, "admin_1"));
    const auto gm_id = static_cast<std::uint32_t>(account_id(tw, "gm_uno"));
    const auto player = static_cast<std::uint32_t>(account_id(tw, "aldara"));
    store::set_access_level(tw.auth_db(), admin, -1, 3, 0, db::unix_now());
    store::set_access_level(tw.auth_db(), gm_id, -1, 2, 0, db::unix_now());
    auto a = tw.connect();
    TF_CHECK(enter(tw, a, "admin_1") == AuthResult::AUTH_OK);
    auto g = tw.connect();
    TF_CHECK(enter(tw, g, "gm_uno") == AuthResult::AUTH_OK);
    auto* accounts = tw.world().services().get<IAccounts>();
    if (!accounts) return;

    std::optional<SanctionResult> result;
    auto set = [&](std::uint32_t actor, std::uint32_t target, std::uint8_t level) {
        result.reset();
        accounts->set_access_level(actor, target, -1, level, [&](SanctionResult r) { result = r; });
        tw.tick();
        return result;
    };
    TF_CHECK(set(gm_id, gm_id, 3) == SanctionResult::denied);    // a GM gives himself admin
    TF_CHECK(set(gm_id, player, 1) == SanctionResult::denied);   // only administrators
    TF_CHECK(set(admin, admin, 2) == SanctionResult::denied);    // never their own
    TF_CHECK(set(admin, player, 3) == SanctionResult::denied);   // never equal to theirs
    TF_CHECK(set(admin, player, 2) == SanctionResult::ok);
    TF_CHECK_EQ(store::access_level(tw.auth_db(), player, 1), 2);
    TF_CHECK(set(0, player, 3) == SanctionResult::ok);           // the console
    TF_CHECK(count(tw, "SELECT COUNT(*) FROM gm_action_log WHERE permission = 'access.grant' AND allowed = 0") >= 4);
}

TF_TEST(s01_core_without_the_system_still_accepts_banned_tickets) {
    // The hook is optional: the core alone behaves as before.
    test::TestWorld tw;
    tw.make_ticket("aldara");
    store::add_ban(tw.auth_db(), {account_id(tw, "aldara"), store::BanKind::ban, 0, 0, "x", ""}, db::unix_now());
    auto client = tw.connect();
    TF_CHECK(enter(tw, client, "aldara") == AuthResult::AUTH_OK);
}
