// System 01 · Cuentas y acceso: the authserver API at AuthService level
// (docs/sistemas/01-cuentas-y-acceso.md, "Casos de prueba") and over real HTTP.
#include "auth/account_store.hpp"
#include "auth/auth_server.hpp"
#include "auth/auth_service.hpp"
#include "common/crypto.hpp"
#include "common/db/migrations.hpp"
#include "common/log.hpp"
#include "tests/support/mock_client.hpp"
#include "tests/tf_test.hpp"

#include <httplib.h>

#include <atomic>
#include <filesystem>
#include <memory>
#include <sstream>
#include <thread>

using namespace tf;
using nlohmann::json;

namespace {

constexpr std::int64_t kStart = 1'800'000'000;  // a fixed "now" for the injected clock
const std::string kPassword = "secreto123";
const std::string kIp = "203.0.113.7";

struct Fixture {
    std::shared_ptr<std::int64_t> clock = std::make_shared<std::int64_t>(kStart);
    std::unique_ptr<auth::AuthService> service;

    explicit Fixture(const std::function<void(auth::AuthSettings&)>& tweak = {}, const std::string& path = ":memory:") {
        auto db = db::Database::open(path);
        auto result = db::apply_migrations(*db, std::filesystem::path(TF_SQL_DIR) / "auth");
        if (!result.ok()) throw std::runtime_error(result.error);
        db->exec("INSERT INTO realmlist (id, name, address, port, online) VALUES (1, 'Brumaria', '127.0.0.1', 7401, 1)");
        auth::AuthSettings settings;
        settings.argon2 = {1024, 1, 1};  // cheap hashes: the tests do many logins
        settings.common_passwords = {"1234567890", "contrasena123"};
        settings.hash_key = crypto::Bytes(32, 7);
        auto now = clock;
        settings.clock = [now] { return *now; };
        if (tweak) tweak(settings);
        service = std::make_unique<auth::AuthService>(std::move(db), std::move(settings));
    }

    void advance(std::int64_t seconds) { *clock += seconds; }

    static json reg(const std::string& user, const std::string& pass = kPassword, const std::string& email = "") {
        json body{{"username", user},       {"password", pass},       {"client_version", kProtocolVersion},
                  {"age_confirmed", true},  {"privacy_version", "1"}, {"rules_version", "1"}};
        if (!email.empty()) body["email"] = email;
        return body;
    }
    std::string register_account(const std::string& user, const std::string& pass = kPassword, const std::string& email = "",
                                 const std::string& ip = kIp) {
        return service->register_account(reg(user, pass, email), ip).body.value("result", std::string());
    }
    json logon(const std::string& user, const std::string& pass = kPassword, const std::string& ip = kIp) {
        return service->logon({{"username", user}, {"password", pass}, {"client_version", kProtocolVersion}}, ip).body;
    }
    std::string token(const std::string& user, const std::string& pass = kPassword) {
        return logon(user, pass).value("session_token", std::string());
    }
    std::int64_t account_id(const std::string& user) {
        return service->with_db([&](db::Database& db) {
            auto stmt = db.prepare("SELECT id FROM account WHERE username = ?1");
            stmt.bind(1, user);
            return stmt.step() ? stmt.column_int(0) : std::int64_t{0};
        });
    }
    std::int64_t count(const std::string& sql) {
        return service->with_db([&](db::Database& db) {
            auto stmt = db.prepare(sql);
            stmt.step();
            return stmt.column_int(0);
        });
    }
};

std::string result_of(const json& body) { return body.value("result", std::string()); }

// Captures the log lines of a block at a given level, then restores a silent sink.
std::string capture_log(log::Level level, const std::function<void()>& fn) {
    std::ostringstream out;
    log::init("tests", level, &out);
    fn();
    static std::ostringstream sink;
    log::init("tests", log::Level::debug, &sink);
    return out.str();
}

}  // namespace

// ------------------------------------------------------------ register ---

TF_TEST(auth_register_requirements) {
    Fixture f;
    // R4: without the age declaration or with old versions -> terms required.
    auto no_terms = json{{"username", "aldara"}, {"password", kPassword}, {"client_version", kProtocolVersion}};
    TF_CHECK_EQ(result_of(f.service->register_account(no_terms, kIp).body), std::string("REGISTER_TERMS_REQUIRED"));
    auto old_policy = Fixture::reg("aldara");
    old_policy["privacy_version"] = "0";
    TF_CHECK_EQ(result_of(f.service->register_account(old_policy, kIp).body), std::string("REGISTER_TERMS_REQUIRED"));
    auto wrong_version = Fixture::reg("aldara");
    wrong_version["client_version"] = 9;
    TF_CHECK_EQ(result_of(f.service->register_account(wrong_version, kIp).body), std::string("REGISTER_VERSION_INVALID"));

    // R2: 3-16 characters, upper case lowered.
    TF_CHECK_EQ(f.register_account("ab"), std::string("REGISTER_INVALID_USERNAME"));
    TF_CHECK_EQ(f.register_account("abcdefghijklmnopq"), std::string("REGISTER_INVALID_USERNAME"));
    TF_CHECK_EQ(f.register_account("bad-name"), std::string("REGISTER_INVALID_USERNAME"));
    TF_CHECK_EQ(f.register_account("Abc", kPassword, "", "10.0.0.1"), std::string("REGISTER_OK"));
    TF_CHECK(f.account_id("abc") != 0);
    TF_CHECK_EQ(f.register_account("abcdefghijklmnop", kPassword, "", "10.0.0.1"), std::string("REGISTER_OK"));

    // R3: 10-128, not the username, not common.
    TF_CHECK_EQ(f.register_account("bran", "123456789"), std::string("REGISTER_WEAK_PASSWORD"));
    TF_CHECK_EQ(f.register_account("bran", std::string(129, 'x')), std::string("REGISTER_WEAK_PASSWORD"));
    TF_CHECK_EQ(f.register_account("bran_bran_1", "BRAN_BRAN_1"), std::string("REGISTER_WEAK_PASSWORD"));
    TF_CHECK_EQ(f.register_account("bran", "1234567890"), std::string("REGISTER_WEAK_PASSWORD"));
    TF_CHECK_EQ(f.register_account("bran", std::string(128, 'x'), "", "10.0.0.2"), std::string("REGISTER_OK"));

    // R5: email optional, normalised, invalid rejected, repeated = same answer and no account.
    TF_CHECK_EQ(f.register_account("cora", kPassword, "no-es-un-correo"), std::string("REGISTER_INVALID_EMAIL"));
    TF_CHECK_EQ(f.register_account("cora", kPassword, "  Cora@Example.ORG "), std::string("REGISTER_OK"));
    TF_CHECK_EQ(f.count("SELECT COUNT(*) FROM account WHERE email = 'cora@example.org'"), 1);
    TF_CHECK_EQ(f.register_account("dana", kPassword, "cora@example.org", "10.0.0.3"), std::string("REGISTER_OK"));
    TF_CHECK_EQ(f.account_id("dana"), 0);
    TF_CHECK_EQ(f.register_account("cora", kPassword, "", "10.0.0.3"), std::string("REGISTER_USERNAME_TAKEN"));

    // The declaration date and versions are stored; never a birth date.
    TF_CHECK_EQ(f.count("SELECT COUNT(*) FROM account WHERE username = 'cora' AND age_confirmed_at = 1800000000"
                        " AND privacy_version = '1' AND rules_version = '1' AND password_hash LIKE '$argon2id$%'"),
                1);
}

TF_TEST(auth_register_three_accounts_per_ip_per_day) {
    Fixture f;
    TF_CHECK_EQ(f.register_account("uno_1"), std::string("REGISTER_OK"));
    TF_CHECK_EQ(f.register_account("dos_2"), std::string("REGISTER_OK"));
    TF_CHECK_EQ(f.register_account("tres_3"), std::string("REGISTER_OK"));
    TF_CHECK_EQ(f.register_account("cuatro_4"), std::string("REGISTER_RATE_LIMITED"));
    TF_CHECK_EQ(f.register_account("cuatro_4", kPassword, "", "198.51.100.1"), std::string("REGISTER_OK"));
    f.advance(24 * 3600 + 1);
    TF_CHECK_EQ(f.register_account("cinco_5"), std::string("REGISTER_OK"));
    // The IP is stored only as a keyed digest.
    TF_CHECK_EQ(f.count("SELECT COUNT(*) FROM account_registration WHERE ip_hash LIKE '%203.0.113.7%'"), 0);
}

// --------------------------------------------------------- rate limits ---

TF_TEST(auth_rate_limit_locks_the_account_for_15_minutes) {
    Fixture f;
    f.register_account("aldara");
    for (int i = 0; i < 4; ++i) TF_CHECK_EQ(result_of(f.logon("aldara", "mala-clave-1")), std::string("LOGON_INVALID_CREDENTIALS"));
    // R19: a correct login resets the account counter.
    TF_CHECK_EQ(result_of(f.logon("aldara")), std::string("LOGON_OK"));
    for (int i = 0; i < 4; ++i) f.logon("aldara", "mala-clave-1");
    TF_CHECK_EQ(result_of(f.logon("aldara")), std::string("LOGON_OK"));

    for (int i = 0; i < 5; ++i) f.logon("aldara", "mala-clave-1", "198.51.100." + std::to_string(i));
    auto blocked = f.logon("aldara");  // good password, any IP: still blocked
    TF_CHECK_EQ(result_of(blocked), std::string("LOGON_RATE_LIMITED"));
    TF_CHECK(blocked.value("retry_after", 0) > 0 && blocked.value("retry_after", 0) <= 900);
    f.advance(15 * 60);
    TF_CHECK_EQ(result_of(f.logon("aldara")), std::string("LOGON_OK"));
    // Never an automatic ban.
    TF_CHECK_EQ(f.count("SELECT COUNT(*) FROM account_ban"), 0);
}

TF_TEST(auth_rate_limit_locks_an_ip_after_20_failures) {
    Fixture f;
    f.register_account("aldara");
    for (int i = 0; i < 20; ++i) f.logon("nadie" + std::to_string(i), "mala-clave-1", "192.0.2.50");
    TF_CHECK_EQ(result_of(f.logon("aldara", kPassword, "192.0.2.50")), std::string("LOGON_RATE_LIMITED"));
    TF_CHECK_EQ(result_of(f.logon("aldara", kPassword, "192.0.2.51")), std::string("LOGON_OK"));
}

TF_TEST(auth_argon2_queue_full_answers_server_busy) {
    Fixture f([](auth::AuthSettings& s) {
        s.argon2_max_concurrent = 1;
        s.argon2_max_waiting = 0;
    });
    f.register_account("aldara");
    {
        auto held = f.service->argon2_gate().try_enter();
        TF_CHECK(held.has_value());
        TF_CHECK_EQ(result_of(f.logon("aldara")), std::string("LOGON_SERVER_BUSY"));
    }
    TF_CHECK_EQ(result_of(f.logon("aldara")), std::string("LOGON_OK"));
}

TF_TEST(auth_rehash_on_login_when_parameters_were_raised) {
    Fixture f([](auth::AuthSettings& s) { s.argon2 = {2048, 1, 1}; });
    const auto old_hash = crypto::argon2id_hash(kPassword, {1024, 1, 1});
    f.service->with_db([&](db::Database& db) {
        db.prepare("INSERT INTO account (username, password_hash, created_at) VALUES ('viejo', ?1, 0)").bind(1, old_hash).run();
        return 0;
    });
    TF_CHECK_EQ(result_of(f.logon("viejo")), std::string("LOGON_OK"));
    TF_CHECK_EQ(f.count("SELECT COUNT(*) FROM account WHERE username = 'viejo' AND password_hash LIKE '%m=2048,%'"), 1);
    TF_CHECK_EQ(result_of(f.logon("viejo")), std::string("LOGON_OK"));
}

// ------------------------------------------------- bans and suspensions ---

TF_TEST(auth_ban_and_suspension_block_login_with_the_player_reason) {
    Fixture f;
    f.register_account("aldara");
    const auto id = f.account_id("aldara");
    f.service->with_db([&](db::Database& db) {
        return auth::store::add_ban(db, {id, auth::store::BanKind::suspension, kStart + 3600, 0, "Lenguaje ofensivo", "nota interna"}, kStart);
    });
    auto suspended = f.logon("aldara");
    TF_CHECK_EQ(result_of(suspended), std::string("LOGON_SUSPENDED"));
    TF_CHECK_EQ(suspended.value("reason", std::string()), std::string("Lenguaje ofensivo"));
    TF_CHECK_EQ(suspended.value("ends_at", std::int64_t{0}), kStart + 3600);
    TF_CHECK(suspended.dump().find("nota interna") == std::string::npos);
    // Wrong password on a sanctioned account reveals nothing.
    TF_CHECK_EQ(result_of(f.logon("aldara", "mala-clave-1")), std::string("LOGON_INVALID_CREDENTIALS"));

    // R33: the suspension ends by itself.
    f.advance(3600);
    f.service->run_maintenance();
    TF_CHECK_EQ(f.count("SELECT COUNT(*) FROM account_ban WHERE active = 1"), 0);
    TF_CHECK_EQ(result_of(f.logon("aldara")), std::string("LOGON_OK"));

    f.service->with_db([&](db::Database& db) {
        return auth::store::add_ban(db, {id, auth::store::BanKind::ban, 0, 2, "Trampas", ""}, kStart);
    });
    auto banned = f.logon("aldara");
    TF_CHECK_EQ(result_of(banned), std::string("LOGON_BANNED"));
    TF_CHECK_EQ(banned.value("reason", std::string()), std::string("Trampas"));
}

TF_TEST(auth_banned_ip_cannot_register_or_log_in) {
    Fixture f;
    f.register_account("aldara");
    const auto ip_hash = f.service->ip_digest("192.0.2.99");
    f.service->with_db([&](db::Database& db) {
        auth::store::add_ip_ban(db, ip_hash, 0, 2, "", kStart);
        return 0;
    });
    TF_CHECK_EQ(result_of(f.logon("aldara", kPassword, "192.0.2.99")), std::string("LOGON_BANNED"));
    TF_CHECK_EQ(f.register_account("bran", kPassword, "", "192.0.2.99"), std::string("REGISTER_RATE_LIMITED"));
    TF_CHECK_EQ(result_of(f.logon("aldara")), std::string("LOGON_OK"));
    // The login stores the last IP digest (for 19's ".banear ip"), never the IP.
    TF_CHECK_EQ(f.count("SELECT COUNT(*) FROM account WHERE last_ip_hash IS NOT NULL AND last_ip_hash NOT LIKE '%203.0%'"), 1);
}

// ------------------------------------------------- permissions and levels ---

TF_TEST(auth_permissions_by_level_with_overrides_where_deny_wins) {
    Fixture f;
    f.register_account("gm_uno");
    const auto id = f.account_id("gm_uno");
    f.service->with_db([&](db::Database& db) {
        using namespace auth::store;
        TF_CHECK_EQ(access_level(db, id, 1), 0);
        TF_CHECK(permissions(db, id, 1).empty());
        set_access_level(db, id, 1, 2, 0, kStart);  // GM only in realm 1
        TF_CHECK_EQ(access_level(db, id, 1), 2);
        TF_CHECK_EQ(access_level(db, id, 2), 0);
        auto gm = permissions(db, id, 1);
        TF_CHECK(gm.contains("account.ban") && gm.contains("account.mute"));  // includes the moderator ones
        TF_CHECK(!gm.contains("access.grant"));
        // Deny wins, even if another row grants it.
        set_permission_override(db, id, kAllRealms, "account.mute", false, 0, kStart);
        set_permission_override(db, id, 1, "account.mute", true, 0, kStart);
        TF_CHECK(!permissions(db, id, 1).contains("account.mute"));
        set_permission_override(db, id, 1, "access.grant", true, 0, kStart);
        TF_CHECK(permissions(db, id, 1).contains("access.grant"));
        return 0;
    });
}

TF_TEST(auth_realm_list_hides_closed_realms_and_counts_characters) {
    Fixture f;
    f.register_account("aldara");
    const auto id = f.account_id("aldara");
    f.service->with_db([&](db::Database& db) {
        db.exec("INSERT INTO realmlist (id, name, address, port, online, allowed_access_level) VALUES (2, 'Pruebas', '127.0.0.1', 7402, 1, 1)");
        db.prepare("INSERT INTO realm_characters (realm_id, account_id, num_chars) VALUES (1, ?1, 3)").bind(1, id).run();
        return 0;
    });
    const auto token = f.token("aldara");
    auto list = f.service->realms(token).body["realms"];
    TF_CHECK_EQ(list.size(), 1u);
    TF_CHECK_EQ(list[0]["characters"], 3);
    TF_CHECK_EQ(result_of(f.service->realm_ticket(token, {{"realm_id", 2}}).body), std::string("TICKET_UNKNOWN_REALM"));
    f.service->with_db([&](db::Database& db) {
        auth::store::set_access_level(db, id, 2, 1, 0, kStart);
        return 0;
    });
    TF_CHECK_EQ(f.service->realms(token).body["realms"].size(), 2u);
}

TF_TEST(auth_realm_ticket_rate_limit_three_per_minute) {
    Fixture f;
    f.register_account("aldara");
    const auto token = f.token("aldara");
    for (int i = 0; i < 3; ++i) TF_CHECK_EQ(result_of(f.service->realm_ticket(token, {{"realm_id", 1}}).body), std::string("TICKET_OK"));
    TF_CHECK_EQ(result_of(f.service->realm_ticket(token, {{"realm_id", 1}}).body), std::string("TICKET_RATE_LIMITED"));
    f.advance(60);
    TF_CHECK_EQ(result_of(f.service->realm_ticket(token, {{"realm_id", 1}}).body), std::string("TICKET_OK"));
}

namespace {

// The worldserver writes in the same file (used tickets, characters of each realm):
// `work` runs while another connection writes without rest.
void while_another_process_writes(const std::function<void(Fixture&)>& work) {
    const auto dir = std::filesystem::temp_directory_path() / ("tf_auth_busy_" + crypto::to_hex(crypto::random_bytes(8)));
    std::filesystem::create_directories(dir);
    {
        const std::string path = (dir / "auth.db").string();
        Fixture f({}, path);
        std::atomic<bool> stop = false;
        std::thread writer([&] {
            auto other = db::Database::open(path);
            while (!stop) {
                try {
                    other->exec("UPDATE realmlist SET port = port + 1");
                } catch (const db::DbError&) {  // its own wait is not what is tested
                }
            }
        });
        work(f);
        stop = true;
        writer.join();
    }
    std::error_code ignored;
    std::filesystem::remove_all(dir, ignored);
}

// How many of `times` go wrong.
int failures(int times, const std::function<void()>& one) {
    int failed = 0;
    for (int i = 0; i < times; ++i) {
        try {
            one();
        } catch (const std::exception&) {
            ++failed;
        }
    }
    return failed;
}

}  // namespace

TF_TEST(auth_realm_ticket_is_given_while_another_process_writes) {
    while_another_process_writes([](Fixture& f) {
        f.register_account("aldara");
        const auto token = f.token("aldara");
        int given = 0;
        TF_CHECK_EQ(failures(400, [&] {
            f.advance(60);
            given += result_of(f.service->realm_ticket(token, {{"realm_id", 1}}).body) == "TICKET_OK";
        }), 0);
        TF_CHECK_EQ(given, 400);
    });
}

// An error would tell which emails exist (R43), and a wrong code has to be counted.
TF_TEST(auth_recovery_works_while_another_process_writes) {
    while_another_process_writes([](Fixture& f) {
        f.register_account("aldara", kPassword, "aldara@example.org");
        TF_CHECK_EQ(failures(300, [&] {
            f.advance(3601);
            f.service->recovery_request({{"email", "aldara@example.org"}});
            f.service->recovery_confirm({{"email", "aldara@example.org"}, {"code", "MALO1234"}, {"new_password", "nueva-clave-1"}});
        }), 0);
        TF_CHECK_EQ(f.count("SELECT COUNT(*) FROM account_recovery"), 300);
        TF_CHECK_EQ(f.count("SELECT SUM(attempts) FROM account_recovery"), 300);
    });
}

// ------------------------------------------------------ password change ---

TF_TEST(auth_password_change_closes_the_other_tokens) {
    Fixture f;
    f.register_account("aldara");
    const auto mine = f.token("aldara");
    const auto other = f.token("aldara");
    f.service->realm_ticket(other, {{"realm_id", 1}});
    TF_CHECK_EQ(f.count("SELECT COUNT(*) FROM realm_ticket WHERE used_at IS NULL"), 1);

    auto wrong = f.service->change_password(mine, {{"current_password", "mala-clave-1"}, {"new_password", "nueva-clave-1"}}, kIp);
    TF_CHECK_EQ(result_of(wrong.body), std::string("ACCOUNT_INVALID_PASSWORD"));
    TF_CHECK_EQ(wrong.body.value("operation", std::string()), std::string("password"));
    auto weak = f.service->change_password(mine, {{"current_password", kPassword}, {"new_password", "corta"}}, kIp);
    TF_CHECK_EQ(result_of(weak.body), std::string("ACCOUNT_WEAK_PASSWORD"));

    auto ok = f.service->change_password(mine, {{"current_password", kPassword}, {"new_password", "nueva-clave-1"}}, kIp);
    TF_CHECK_EQ(result_of(ok.body), std::string("ACCOUNT_OK"));
    TF_CHECK_EQ(ok.body.value("sessions_closed", 0), 1);
    TF_CHECK_EQ(f.service->realms(mine).status, 200);
    TF_CHECK_EQ(f.service->realms(other).status, 401);
    TF_CHECK_EQ(f.count("SELECT COUNT(*) FROM realm_ticket WHERE used_at IS NULL"), 0);
    TF_CHECK_EQ(result_of(f.logon("aldara")), std::string("LOGON_INVALID_CREDENTIALS"));
    TF_CHECK_EQ(result_of(f.logon("aldara", "nueva-clave-1")), std::string("LOGON_OK"));
    TF_CHECK_EQ(f.service->change_password("token-falso", {{"current_password", "a"}, {"new_password", "b"}}, kIp).status, 401);
}

TF_TEST(auth_password_change_wrong_current_counts_as_failed_login) {
    Fixture f;
    f.register_account("aldara");
    const auto token = f.token("aldara");
    for (int i = 0; i < 5; ++i) {
        f.service->change_password(token, {{"current_password", "mala-clave-1"}, {"new_password", "nueva-clave-1"}}, kIp);
    }
    TF_CHECK_EQ(result_of(f.logon("aldara")), std::string("LOGON_RATE_LIMITED"));
}

// ---------------------------------------------------- deletion and RGPD ---

TF_TEST(auth_delete_request_is_cancelled_by_a_login) {
    Fixture f;
    f.register_account("aldara");
    const auto token = f.token("aldara");
    TF_CHECK_EQ(result_of(f.service->request_deletion(token, {{"password", "mala-clave-1"}}).body), std::string("ACCOUNT_INVALID_PASSWORD"));
    auto ok = f.service->request_deletion(token, {{"password", kPassword}});
    TF_CHECK_EQ(result_of(ok.body), std::string("ACCOUNT_OK"));
    TF_CHECK_EQ(ok.body.value("delete_at", std::int64_t{0}), kStart + 14 * 24 * 3600);
    TF_CHECK_EQ(result_of(f.service->request_deletion(token, {{"password", kPassword}}).body), std::string("ACCOUNT_DELETE_PENDING"));

    f.advance(13 * 24 * 3600);
    f.service->run_maintenance();
    auto login = f.logon("aldara");
    TF_CHECK_EQ(result_of(login), std::string("LOGON_OK"));
    TF_CHECK_EQ(login.value("deletion_cancelled", false), true);
    TF_CHECK_EQ(f.logon("aldara").value("deletion_cancelled", true), false);
    f.advance(2 * 24 * 3600);
    f.service->run_maintenance();
    TF_CHECK(f.account_id("aldara") != 0);
}

TF_TEST(auth_delete_after_14_days_removes_the_account_and_keeps_the_ban_by_email) {
    Fixture f;
    f.register_account("aldara", kPassword, "aldara@example.org");
    const auto id = f.account_id("aldara");
    const auto token = f.token("aldara");
    f.service->realm_ticket(token, {{"realm_id", 1}});
    f.service->with_db([&](db::Database& db) {
        return auth::store::add_ban(db, {id, auth::store::BanKind::ban, 0, 2, "Trampas", ""}, kStart);
    });
    f.service->request_deletion(token, {{"password", kPassword}});
    f.advance(14 * 24 * 3600);
    f.service->run_maintenance();

    TF_CHECK_EQ(f.account_id("aldara"), 0);
    TF_CHECK_EQ(f.count("SELECT COUNT(*) FROM account WHERE email IS NOT NULL"), 0);
    TF_CHECK_EQ(f.count("SELECT COUNT(*) FROM auth_session"), 0);
    TF_CHECK_EQ(f.count("SELECT COUNT(*) FROM realm_ticket"), 0);
    TF_CHECK_EQ(f.count("SELECT COUNT(*) FROM account_deletion WHERE account_id = " + std::to_string(id)), 1);
    TF_CHECK_EQ(f.count("SELECT COUNT(*) FROM account_ban WHERE account_id IS NULL AND email_hash IS NOT NULL AND active = 1"), 1);

    // R41: the same email cannot come back while the ban lasts (same answer, nothing created).
    TF_CHECK_EQ(f.register_account("aldara2", kPassword, "Aldara@example.org", "10.1.1.1"), std::string("REGISTER_OK"));
    TF_CHECK_EQ(f.account_id("aldara2"), 0);
}

TF_TEST(auth_export_request_and_admin_export) {
    Fixture f;
    f.register_account("aldara", kPassword, "aldara@example.org");
    f.register_account("admin_1");
    const auto aldara = f.account_id("aldara");
    TF_CHECK_EQ(result_of(f.service->request_export(f.token("aldara")).body), std::string("ACCOUNT_OK"));
    TF_CHECK_EQ(f.count("SELECT COUNT(*) FROM data_export_request WHERE fulfilled_at IS NULL"), 1);

    const auto admin_token = f.token("admin_1");
    TF_CHECK_EQ(f.service->admin_export(admin_token, aldara).status, 403);
    TF_CHECK_EQ(f.count("SELECT COUNT(*) FROM gm_action_log WHERE permission = 'account.export' AND allowed = 0"), 1);
    const auto admin_id = f.account_id("admin_1");
    f.service->with_db([&](db::Database& db) {
        auth::store::set_access_level(db, admin_id, auth::store::kAllRealms, 3, 0, kStart);
        return 0;
    });
    auto exported = f.service->admin_export(admin_token, aldara);
    TF_CHECK_EQ(exported.status, 200);
    TF_CHECK_EQ(exported.body["account"]["username"], "aldara");
    TF_CHECK_EQ(exported.body["account"]["email"], "aldara@example.org");
    TF_CHECK(exported.body.dump().find("argon2") == std::string::npos);  // never the hash
    TF_CHECK_EQ(f.count("SELECT COUNT(*) FROM data_export_request WHERE fulfilled_at IS NOT NULL"), 1);
}

// ------------------------------------------------------------ recovery ---

namespace {
std::string code_in(const std::string& log_text) {
    const auto at = log_text.find("\"code\":\"");
    return at == std::string::npos ? std::string() : log_text.substr(at + 8, 8);
}
}  // namespace

TF_TEST(auth_recovery_code_only_in_the_debug_log) {
    Fixture f;
    f.register_account("aldara", kPassword, "aldara@example.org");
    const auto info = capture_log(log::Level::info, [&] {
        TF_CHECK_EQ(result_of(f.service->recovery_request({{"email", "aldara@example.org"}}).body), std::string("ACCOUNT_OK"));
    });
    TF_CHECK(code_in(info).empty());
    TF_CHECK(info.find("auth.recovery_requested") != std::string::npos);
    TF_CHECK(info.find("aldara") == std::string::npos);

    // Unknown email: identical answer.
    auto unknown = f.service->recovery_request({{"email", "nadie@example.org"}});
    TF_CHECK_EQ(unknown.body, f.service->recovery_request({{"email", "aldara@example.org"}}).body);
}

TF_TEST(auth_recovery_confirm_sets_the_password_and_closes_sessions) {
    Fixture f;
    f.register_account("aldara", kPassword, "aldara@example.org");
    const auto token = f.token("aldara");
    const auto debug = capture_log(log::Level::debug, [&] { f.service->recovery_request({{"email", "aldara@example.org"}}); });
    const auto code = code_in(debug);
    TF_CHECK_EQ(code.size(), 8u);

    auto confirm = [&](const std::string& c, const std::string& pass) {
        return result_of(f.service->recovery_confirm({{"email", "aldara@example.org"}, {"code", c}, {"new_password", pass}}).body);
    };
    TF_CHECK_EQ(confirm("ZZZZZZZZ", "nueva-clave-1"), std::string("ACCOUNT_INVALID_CODE"));
    TF_CHECK_EQ(confirm(code, "corta"), std::string("ACCOUNT_WEAK_PASSWORD"));
    TF_CHECK_EQ(confirm(code, "nueva-clave-1"), std::string("ACCOUNT_OK"));
    TF_CHECK_EQ(confirm(code, "otra-clave-22"), std::string("ACCOUNT_INVALID_CODE"));  // one use
    TF_CHECK_EQ(f.service->realms(token).status, 401);
    TF_CHECK_EQ(result_of(f.logon("aldara", "nueva-clave-1")), std::string("LOGON_OK"));
}

TF_TEST(auth_recovery_limits_requests_and_attempts) {
    Fixture f;
    f.register_account("aldara", kPassword, "aldara@example.org");
    std::string code;
    for (int i = 0; i < 4; ++i) f.advance(1), f.service->recovery_request({{"email", "aldara@example.org"}});
    TF_CHECK_EQ(f.count("SELECT COUNT(*) FROM account_recovery"), 3);  // 3 per hour
    f.advance(3600);
    const auto debug = capture_log(log::Level::debug, [&] { f.service->recovery_request({{"email", "aldara@example.org"}}); });
    code = code_in(debug);
    for (int i = 0; i < 5; ++i) {
        f.service->recovery_confirm({{"email", "aldara@example.org"}, {"code", "WRONG123"}, {"new_password", "nueva-clave-1"}});
    }
    // 5 wrong attempts void even the right code.
    TF_CHECK_EQ(result_of(f.service->recovery_confirm({{"email", "aldara@example.org"}, {"code", code}, {"new_password", "nueva-clave-1"}}).body),
                std::string("ACCOUNT_INVALID_CODE"));
    // 30 minutes of validity.
    f.advance(3600);
    const auto again = code_in(capture_log(log::Level::debug, [&] { f.service->recovery_request({{"email", "aldara@example.org"}}); }));
    f.advance(30 * 60);
    TF_CHECK_EQ(result_of(f.service->recovery_confirm({{"email", "aldara@example.org"}, {"code", again}, {"new_password", "nueva-clave-1"}}).body),
                std::string("ACCOUNT_INVALID_CODE"));
}

// --------------------------------------------------------- observability ---

TF_TEST(auth_logs_never_contain_username_email_password_or_ip) {
    Fixture f;
    const auto text = capture_log(log::Level::debug, [&] {
        f.register_account("zoltana", "clave-secreta-77", "zoltana@example.org");
        f.logon("zoltana", "mala-clave-99");
        const auto token = f.token("zoltana", "clave-secreta-77");
        f.service->change_password(token, {{"current_password", "clave-secreta-77"}, {"new_password", "otra-secreta-88"}}, kIp);
        f.service->realm_ticket(token, {{"realm_id", 1}});
        for (int i = 0; i < 6; ++i) f.logon("zoltana", "mala-clave-99");
    });
    TF_CHECK(text.find("auth.logon") != std::string::npos);
    for (const char* secret : {"zoltana", "clave-secreta-77", "otra-secreta-88", "mala-clave-99", "example.org", "203.0.113.7"}) {
        if (text.find(secret) != std::string::npos) TF_CHECK(!"the log contains personal data");
    }
}

// ---------------------------------------------------------- real HTTP ---

TF_TEST(auth_e2e_account_routes_over_http) {
    auto db = db::Database::open(":memory:");
    db::apply_migrations(*db, std::filesystem::path(TF_SQL_DIR) / "auth");
    auth::AuthSettings settings;
    settings.argon2 = {1024, 1, 1};
    auth::AuthService service(std::move(db), std::move(settings));
    auth::AuthServer http(service);
    TF_CHECK(http.start({"127.0.0.1", 0, "", "", true}));
    const auto base = "http://127.0.0.1:" + std::to_string(http.port());

    httplib::Client raw(base);
    auto terms = raw.Get("/v1/terms");
    TF_CHECK(terms && terms->status == 200);
    if (terms) TF_CHECK_EQ(json::parse(terms->body)["minimum_age"], 14);

    auto odd = Fixture::reg("aldara");
    odd["privacy_version"] = 1;  // a number where a text goes
    auto refused = raw.Post("/v1/register", odd.dump(), "application/json");
    TF_CHECK(refused && refused->status == 400);

    test::MockClient client(base);
    TF_CHECK_EQ(result_of(client.register_account("aldara", kPassword)), std::string("REGISTER_OK"));
    TF_CHECK_EQ(result_of(client.logon("aldara", kPassword)), std::string("LOGON_OK"));
    auto changed = client.change_password(kPassword, "nueva-clave-1");
    TF_CHECK_EQ(result_of(changed), std::string("ACCOUNT_OK"));
    TF_CHECK_EQ(result_of(client.logon("aldara", "nueva-clave-1")), std::string("LOGON_OK"));
    TF_CHECK_EQ(result_of(client.request_deletion("nueva-clave-1")), std::string("ACCOUNT_OK"));
    auto relog = client.logon("aldara", "nueva-clave-1");
    TF_CHECK_EQ(relog.value("deletion_cancelled", false), true);
    TF_CHECK_EQ(result_of(client.recovery_request("nadie@example.org")), std::string("ACCOUNT_OK"));

    test::MockClient stranger(base);
    TF_CHECK(stranger.change_password("a", "b").contains("error"));
    TF_CHECK_EQ(stranger.last_status(), 401);
    http.stop();
}
