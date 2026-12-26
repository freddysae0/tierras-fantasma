// tf_loadbots: hundreds of players without graphics against a local realm, to
// find out how many it can hold (docs/arquitectura/prueba-de-carga.md).
// tools/carga.py starts the servers and drives it; by hand:
//
//   tf_loadbots prepare --bots 100 --auth https://127.0.0.1:7600
//   tf_loadbots run     --bots 100 --auth https://127.0.0.1:7600 [--crowd] [--plain]
//
// "prepare" registers the accounts and creates their characters. "run" reads
// orders from the standard input, one per line, and answers with JSON lines:
//   bots N     that many bots at once (they enter little by little; --ramp per second)
//   status     how many are in the world
//   measure    forget what was measured until now
//   report     what was measured since the last "measure"
//   quit       everybody leaves
//
// The password of the accounts comes in TF_LOAD_PASSWORD. Only servers of this
// machine are accepted.
#include "common/opcodes.hpp"
#include "tests/support/mock_client.hpp"
#include "tools/loadbots/bot.hpp"
#include "tools/loadbots/bot_rules.hpp"

#include <algorithm>
#include <atomic>
#include <cstdlib>
#include <iostream>
#include <mutex>
#include <optional>
#include <string>
#include <thread>
#include <vector>

namespace {

using namespace std::chrono_literals;
using namespace tf::load;
using nlohmann::json;

struct Options {
    bool prepare = false;
    std::size_t bots = 0;
    std::string auth_url = "https://127.0.0.1:7600";
    std::string password;
    std::size_t threads = 4;
    double ramp = 10.0;  // logins per second
    BotSettings bot;
};

std::optional<Options> parse(int argc, char** argv) {
    Options o;
    if (argc < 2) return std::nullopt;
    const std::string mode = argv[1];
    if (mode != "prepare" && mode != "run") return std::nullopt;
    o.prepare = o.bot.prepare = mode == "prepare";
    for (int i = 2; i < argc; ++i) {
        const std::string arg = argv[i];
        const bool has_value = i + 1 < argc;
        if (arg == "--crowd") {
            o.bot.crowd = true;
            o.bot.wander_radius = 8.0f;
        } else if (arg == "--plain") o.bot.encrypt = false;
        else if (arg == "--bots" && has_value) o.bots = static_cast<std::size_t>(std::max(0, std::atoi(argv[++i])));
        else if (arg == "--threads" && has_value) o.threads = static_cast<std::size_t>(std::max(1, std::atoi(argv[++i])));
        else if (arg == "--ramp" && has_value) o.ramp = std::max(0.1, std::atof(argv[++i]));
        else if (arg == "--auth" && has_value) o.auth_url = argv[++i];
        else return std::nullopt;
    }
    // Never a load test against somebody else's machine.
    const bool local = o.auth_url.starts_with("https://127.0.0.1:") || o.auth_url.starts_with("https://localhost:") ||
                       o.auth_url.starts_with("http://127.0.0.1:");
    if (!local) {
        std::cerr << "only servers of this machine (127.0.0.1)\n";
        return std::nullopt;
    }
#ifdef _MSC_VER
#pragma warning(push)
#pragma warning(disable : 4996)  // getenv
#endif
    if (const char* password = std::getenv("TF_LOAD_PASSWORD")) o.password = password;
#ifdef _MSC_VER
#pragma warning(pop)
#endif
    if (o.password.empty() || o.bots == 0) return std::nullopt;
    return o;
}

// The bots of one thread. Everything here is touched by that thread, except
// what `mutex` protects.
struct Worker {
    std::vector<std::unique_ptr<Bot>> bots;
    std::mutex mutex;
    std::vector<std::pair<std::size_t, Ticket>> tickets;  // (index in `bots`, ticket): ready to connect
    BotStats stats;
    std::vector<float> round_ms;  // time between two looks at the same bot: is this machine fast enough?
    std::map<std::string, std::size_t> phases;
    std::size_t dead = 0, known = 0;
    std::uint64_t rx = 0, tx = 0, rx_packets = 0, tx_packets = 0;  // since the start
};

class Swarm {
public:
    explicit Swarm(const Options& options) : options_(options), workers_(std::min(options.threads, options.bots)) {
        for (std::size_t i = 0; i < options_.bots; ++i) {
            workers_[i % workers_.size()].bots.push_back(std::make_unique<Bot>(i, options_.bot));
        }
        for (auto& worker : workers_) threads_.emplace_back([this, &worker] { run_worker(worker); });
        for (int i = 0; i < 4; ++i) threads_.emplace_back([this] { run_logins(); });
    }

    ~Swarm() {
        stopping_ = true;
        for (auto& thread : threads_) thread.join();
    }

    void set_target(std::size_t bots) { target_ = std::min(bots, options_.bots); }

    void forget() {
        for (auto& worker : workers_) {
            std::lock_guard lock(worker.mutex);
            worker.stats = {};
            worker.round_ms.clear();
        }
        {
            std::lock_guard lock(login_mutex_);
            login_ms_.clear();
        }
        measured_from_ = Clock::now();
        traffic_from_ = traffic();
    }

    json status() {
        std::map<std::string, std::size_t> phases;
        for (auto& worker : workers_) {
            std::lock_guard lock(worker.mutex);
            for (const auto& [name, count] : worker.phases) phases[name] += count;
        }
        return {{"event", "status"}, {"target", target_.load()}, {"phases", phases}, {"logins_failed", logins_failed_.load()},
                {"tickets_refused", tickets_refused_.load()}};
    }

    json report() {
        BotStats all;
        std::vector<float> round;
        std::size_t dead = 0, known = 0;
        for (auto& worker : workers_) {
            std::lock_guard lock(worker.mutex);
            all.merge(worker.stats);
            round.insert(round.end(), worker.round_ms.begin(), worker.round_ms.end());
            dead += worker.dead;
            known += worker.known;
        }
        auto out = status();
        const auto playing = out["phases"].value("playing", std::size_t{0});
        const double seconds = std::chrono::duration<double>(Clock::now() - measured_from_).count();
        const auto now = traffic();
        const auto per_player = [&](std::uint64_t from, std::uint64_t to) {
            return playing == 0 ? 0.0 : static_cast<double>(to - from) / seconds / static_cast<double>(playing);
        };
        std::vector<float> logins;
        {
            std::lock_guard lock(login_mutex_);
            logins = login_ms_;
        }
        const auto spread = [](std::vector<float>& v) {
            return json{{"samples", v.size()}, {"p50", percentile(v, 50)}, {"p95", percentile(v, 95)}, {"p99", percentile(v, 99)},
                        {"max", percentile(v, 100)}};
        };
        out["event"] = "report";
        out["seconds"] = seconds;
        out["dead"] = dead;
        out["known_entities_per_player"] = playing == 0 ? 0.0 : static_cast<double>(known) / static_cast<double>(playing);
        out["ping_ms"] = spread(all.ping_ms);
        out["move_ms"] = spread(all.move_ms);
        out["enter_ms"] = spread(all.enter_ms);
        out["login_ms"] = spread(logins);
        out["bot_round_ms"] = spread(round);
        out["down_bytes_per_player_s"] = per_player(traffic_from_.received_bytes, now.received_bytes);
        out["up_bytes_per_player_s"] = per_player(traffic_from_.sent_bytes, now.sent_bytes);
        out["down_datagrams_per_player_s"] = per_player(traffic_from_.received_packets, now.received_packets);
        out["up_datagrams_per_player_s"] = per_player(traffic_from_.sent_packets, now.sent_packets);
        out["counters"] = all.counters;
        return out;
    }

private:
    tf::net::EnetClient::Traffic traffic() {
        tf::net::EnetClient::Traffic sum;
        for (auto& worker : workers_) {
            std::lock_guard lock(worker.mutex);
            sum.received_bytes += worker.rx;
            sum.sent_bytes += worker.tx;
            sum.received_packets += worker.rx_packets;
            sum.sent_packets += worker.tx_packets;
        }
        return sum;
    }

    // The HTTPS part blocks (TLS and Argon2), so it has its own threads.
    void run_logins() {
        while (!stopping_) {
            std::size_t index = 0;
            {
                std::lock_guard lock(login_mutex_);
                const auto now = Clock::now();
                if (next_login_ >= target_ || now < login_at_) {
                    index = options_.bots;
                } else {
                    index = next_login_++;
                    login_at_ = std::max(login_at_, now - 100ms) +
                                std::chrono::duration_cast<Clock::duration>(std::chrono::duration<double>(1.0 / options_.ramp));
                }
            }
            if (index == options_.bots) {
                std::this_thread::sleep_for(5ms);
                continue;
            }
            const auto started = Clock::now();
            tf::test::MockClient http(options_.auth_url, false);  // self-signed certificate of this test
            const auto name = account_name(index);
            if (options_.prepare) http.register_account(name, options_.password);
            const auto logon = http.logon(name, options_.password);
            auto ticket = http.request_ticket(1);
            // A person would press the button again: so does the bot, but it is counted.
            for (int attempt = 0; !ticket && attempt < 3; ++attempt) {
                ++tickets_refused_;
                std::this_thread::sleep_for(200ms);
                ticket = http.request_ticket(1);
            }
            if (!ticket) {
                ++logins_failed_;
                std::lock_guard lock(login_mutex_);
                // Status 0: the HTTPS connection itself failed.
                std::cerr << "login of " << name << " failed: logon " << logon.value("result", "no answer") << ", last HTTP status "
                          << http.last_status() << "\n";
                continue;
            }
            {
                std::lock_guard lock(login_mutex_);
                login_ms_.push_back(std::chrono::duration<float, std::milli>(Clock::now() - started).count());
            }
            auto& worker = workers_[index % workers_.size()];
            std::lock_guard lock(worker.mutex);
            worker.tickets.emplace_back(index / workers_.size(), Ticket{ticket->ticket, ticket->address, ticket->port});
        }
    }

    void run_worker(Worker& worker) {
        auto last_round = Clock::now();
        auto last_look = last_round;
        BotStats fresh;
        std::vector<float> rounds;
        while (!stopping_) {
            std::vector<std::pair<std::size_t, Ticket>> tickets;
            {
                std::lock_guard lock(worker.mutex);
                tickets.swap(worker.tickets);
            }
            for (auto& [slot, ticket] : tickets) worker.bots[slot]->start(ticket, Clock::now(), fresh);
            bool any = false;
            for (auto& bot : worker.bots) {
                if (!bot->started()) continue;
                any = true;
                bot->step(Clock::now(), fresh);
            }
            const auto now = Clock::now();
            if (any) rounds.push_back(std::chrono::duration<float, std::milli>(now - last_round).count());
            last_round = now;
            if (now - last_look >= 100ms) {
                last_look = now;
                publish(worker, fresh, rounds);
            }
            std::this_thread::sleep_for(1ms);
        }
        for (auto& bot : worker.bots) bot->leave();
    }

    // Hands over what was measured, so the main thread never touches a bot.
    void publish(Worker& worker, BotStats& fresh, std::vector<float>& rounds) {
        std::map<std::string, std::size_t> phases;
        std::size_t dead = 0, known = 0;
        std::uint64_t rx = 0, tx = 0, rx_packets = 0, tx_packets = 0;
        for (const auto& bot : worker.bots) {
            ++phases[phase_name(bot->phase())];
            const auto t = bot->traffic();
            rx += t.received_bytes;
            tx += t.sent_bytes;
            rx_packets += t.received_packets;
            tx_packets += t.sent_packets;
            if (bot->phase() != Bot::Phase::playing) continue;
            dead += bot->dead() ? 1 : 0;
            known += bot->known_entities();
        }
        std::lock_guard lock(worker.mutex);
        worker.stats.merge(fresh);
        fresh = {};
        worker.round_ms.insert(worker.round_ms.end(), rounds.begin(), rounds.end());
        rounds.clear();
        worker.phases = std::move(phases);
        worker.dead = dead;
        worker.known = known;
        worker.rx = rx;
        worker.tx = tx;
        worker.rx_packets = rx_packets;
        worker.tx_packets = tx_packets;
    }

    Options options_;
    std::vector<Worker> workers_;
    std::vector<std::thread> threads_;
    std::atomic<bool> stopping_{false};
    std::atomic<std::size_t> target_{0};
    std::atomic<std::size_t> logins_failed_{0};
    std::atomic<std::size_t> tickets_refused_{0};  // the authserver did not give it at the first try
    std::mutex login_mutex_;
    std::size_t next_login_ = 0;
    Clock::time_point login_at_{};
    std::vector<float> login_ms_;
    Clock::time_point measured_from_ = Clock::now();
    tf::net::EnetClient::Traffic traffic_from_;
};

void say(const json& line) { std::cout << line.dump() << std::endl; }

int prepare(Swarm& swarm, std::size_t bots) {
    swarm.set_target(bots);
    const auto deadline = Clock::now() + 30s + std::chrono::milliseconds(bots * 600);
    for (;;) {
        std::this_thread::sleep_for(250ms);
        const auto now = swarm.status();
        const auto left = now["phases"].value("left", std::size_t{0});
        const auto lost = now["phases"].value("failed", std::size_t{0}) + now["logins_failed"].get<std::size_t>();
        if (left + lost < bots && Clock::now() < deadline) continue;
        say(swarm.report());
        return left == bots ? 0 : 1;
    }
}

}  // namespace

int main(int argc, char** argv) {
    const auto options = parse(argc, argv);
    if (!options) {
        std::cerr << "usage: tf_loadbots prepare|run --bots N [--auth https://127.0.0.1:7600] [--threads 4] [--ramp 10] [--crowd] [--plain]\n"
                     "       (password of the accounts in TF_LOAD_PASSWORD)\n";
        return 2;
    }
    Swarm swarm(*options);
    if (options->prepare) return prepare(swarm, options->bots);

    say({{"event", "ready"}, {"bots", options->bots}});
    std::string line;
    while (std::getline(std::cin, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line == "quit") break;
        if (line == "status") say(swarm.status());
        else if (line == "report") say(swarm.report());
        else if (line == "measure") {
            swarm.forget();
            say({{"event", "measuring"}});
        } else if (line.starts_with("bots ")) {
            swarm.set_target(static_cast<std::size_t>(std::max(0, std::atoi(line.c_str() + 5))));
            say(swarm.status());
        } else say({{"event", "unknown_order"}, {"order", line}});
    }
    return 0;
}
