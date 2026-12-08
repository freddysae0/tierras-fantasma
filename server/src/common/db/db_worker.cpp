#include "common/db/db_worker.hpp"

#include "common/log.hpp"
#include "common/metrics.hpp"

namespace tf::db {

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

void DbWorker::run_job(const Job& job) {
    const auto start = std::chrono::steady_clock::now();
    bool failed = false;
    try {
        job(*db_);
    } catch (const std::exception& e) {
        failed = true;
        metrics().increment("db.job_errors");
        log::error("db.job_failed", {{"db", db_->path()}, {"error", e.what()}});
    }
    const auto took =
        std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start);
    metrics().increment("db.jobs");
    std::lock_guard lock(mutex_);
    ++stats_.jobs;
    if (failed) ++stats_.errors;
    stats_.total_job_time += took;
    if (took > stats_.max_job_time) stats_.max_job_time = took;
}

void DbWorker::post(Job job, Callback done) {
    if (mode_ == Mode::synchronous) {
        run_job(job);
        if (done) done();
        return;
    }
    {
        std::lock_guard lock(mutex_);
        jobs_.emplace_back(std::move(job), std::move(done));
        if (jobs_.size() > stats_.max_queued) stats_.max_queued = jobs_.size();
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

DbWorkerStats DbWorker::stats() const {
    std::lock_guard lock(mutex_);
    DbWorkerStats copy = stats_;
    copy.queued = jobs_.size();
    return copy;
}

DbWorkerStats DbWorker::take_stats() {
    std::lock_guard lock(mutex_);
    DbWorkerStats copy = stats_;
    copy.queued = jobs_.size();
    stats_ = {};
    stats_.max_queued = jobs_.size();
    return copy;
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
        run_job(item.first);
        {
            std::lock_guard lock(mutex_);
            if (item.second) finished_.push_back(std::move(item.second));
            busy_ = false;
        }
        idle_cv_.notify_all();
    }
}

}  // namespace tf::db
