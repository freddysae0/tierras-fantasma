#include "common/db/db_worker.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"

namespace tf::db {

namespace {

void run_job(const DbWorker::Job& job, Database& db) {
    try {
        job(db);
    } catch (const std::exception& e) {
        metrics().increment("db.job_errors");
        log::error("db.job_failed", {{"db", db.path()}, {"error", e.what()}});
    }
}

}  // namespace

DbWorker::DbWorker(std::unique_ptr<Database> db, Mode mode) : db_(std::move(db)), mode_(mode) {
    if (mode_ == Mode::threaded) thread_ = std::thread([this] { run(); });
}

DbWorker::~DbWorker() {
    if (mode_ == Mode::threaded) {
        {
            std::lock_guard lock(mutex_);
            stopping_ = true;
        }
        cv_.notify_all();
        thread_.join();
    }
}

void DbWorker::post(Job job, Callback done) {
    if (mode_ == Mode::synchronous) {
        run_job(job, *db_);
        if (done) done();
        return;
    }
    {
        std::lock_guard lock(mutex_);
        jobs_.emplace_back(std::move(job), std::move(done));
    }
    cv_.notify_one();
}

std::size_t DbWorker::process_callbacks() {
    std::deque<Callback> ready;
    {
        std::lock_guard lock(mutex_);
        ready.swap(finished_);
    }
    for (auto& callback : ready) callback();
    return ready.size();
}

void DbWorker::drain() {
    if (mode_ == Mode::synchronous) return;
    std::unique_lock lock(mutex_);
    idle_cv_.wait(lock, [this] { return jobs_.empty() && !busy_; });
}

std::size_t DbWorker::queued() const {
    std::lock_guard lock(mutex_);
    return jobs_.size();
}

void DbWorker::run() {
    for (;;) {
        std::pair<Job, Callback> item;
        {
            std::unique_lock lock(mutex_);
            cv_.wait(lock, [this] { return stopping_ || !jobs_.empty(); });
            if (jobs_.empty()) return;  // stopping and nothing left
            item = std::move(jobs_.front());
            jobs_.pop_front();
            busy_ = true;
        }
        run_job(item.first, *db_);
        {
            std::lock_guard lock(mutex_);
            if (item.second) finished_.push_back(std::move(item.second));
            busy_ = false;
        }
        idle_cv_.notify_all();
    }
}

}  // namespace tf::db
