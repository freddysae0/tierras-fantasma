// Asynchronous database access, like DatabaseWorkerPool + QueryCallbackProcessor
// in the WoW emulators: the world thread posts a job, a worker thread runs it on
// its own connection, and the callback runs back on the world thread during
// process_callbacks() (once per tick). The tick never waits for the disk.
//
// Mode::synchronous runs job and callback immediately, on the caller thread:
// it is what the tests use, so they stay deterministic.
#pragma once

#include "common/db/database.hpp"

#include <condition_variable>
#include <deque>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <thread>

namespace tf::db {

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

    // Direct access for startup code (migrations, loading content) before the
    // world loop starts. Never use it from the tick.
    Database& startup_connection() { return *db_; }

private:
    void run();

    std::unique_ptr<Database> db_;
    Mode mode_;
    mutable std::mutex mutex_;
    std::condition_variable cv_;
    std::condition_variable idle_cv_;
    std::deque<std::pair<Job, Callback>> jobs_;
    std::deque<Callback> finished_;
    bool busy_ = false;
    bool stopping_ = false;
    std::thread thread_;
};

}  // namespace tf::db
