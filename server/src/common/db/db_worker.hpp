// Asynchronous database access, like DatabaseWorkerPool + QueryCallbackProcessor
// in the WoW emulators: the world thread posts a job, a worker thread runs it on
// its own connection, and the callback runs back on the world thread during
// process_callbacks() (once per tick). The tick never waits for the disk.
//
// Mode::synchronous runs job and callback immediately, on the caller thread:
// it is what the tests use, so they stay deterministic.
#pragma once

#include "common/db/database.hpp"

#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace tf::db {

// Health of one worker (docs/sistemas/24-persistencia.md, R5). A "window" is
// the time since the last take_stats(): the world logs it as db.stats.
struct DbWorkerStats {
    std::size_t queued = 0;      // jobs waiting right now
    std::size_t max_queued = 0;  // deepest queue in this window
    std::uint64_t jobs = 0;      // jobs finished in this window
    std::uint64_t errors = 0;    // jobs that threw
    std::chrono::microseconds total_job_time{0};
    std::chrono::microseconds max_job_time{0};
};

class DbWorker {
public:
    enum class Mode { threaded, synchronous };

    using Job = std::function<void(Database&)>;
    using Callback = std::function<void()>;

    DbWorker(std::unique_ptr<Database> db, Mode mode);
    ~DbWorker();
    DbWorker(const DbWorker&) = delete;
    DbWorker& operator=(const DbWorker&) = delete;

    // job runs on the worker; done (optional) runs on the thread that calls
    // process_callbacks(). Exceptions thrown by job are logged and the callback
    // still runs, so callers must check their own result state.
    void post(Job job, Callback done = {});

    // Runs the callbacks of finished jobs. Returns how many ran.
    std::size_t process_callbacks();

    // Blocks until every posted job has finished (shutdown, tests).
    void drain();

    std::size_t queued() const;

    // Metrics of the current window; take_stats() also starts a new one.
    DbWorkerStats stats() const;
    DbWorkerStats take_stats();

    // Direct access for startup code (migrations, loading content) before the
    // world loop starts. Never use it from the tick.
    Database& startup_connection() { return *db_; }

private:
    void run();
    void run_job(const Job& job);

    std::unique_ptr<Database> db_;
    Mode mode_;
    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::condition_variable idle_cv_;
    std::deque<std::pair<Job, Callback>> jobs_;
    std::deque<Callback> finished_;
    bool busy_ = false;
    bool stopping_ = false;
    DbWorkerStats stats_;
    std::thread thread_;
};

}  // namespace tf::db
