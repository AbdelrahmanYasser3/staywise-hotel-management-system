#include "hotel/api/database_executor.hpp"

#include <stdexcept>
#include <utility>

namespace hotel::api {

DatabaseExecutor::DatabaseExecutor(std::size_t worker_count, std::size_t max_queued_tasks)
    : max_queued_tasks_(max_queued_tasks)
{
    if (worker_count == 0 || max_queued_tasks_ == 0) {
        throw std::invalid_argument("Database executor limits must be positive");
    }

    workers_.reserve(worker_count);
    for (std::size_t index = 0; index < worker_count; ++index) {
        workers_.emplace_back([this] { workerLoop(); });
    }
}

DatabaseExecutor::~DatabaseExecutor()
{
    {
        std::lock_guard lock{mutex_};
        stopping_ = true;
    }
    ready_.notify_all();
    for (auto& worker : workers_) {
        if (worker.joinable()) {
            worker.join();
        }
    }
}

bool DatabaseExecutor::submit(std::function<void()> task)
{
    {
        std::lock_guard lock{mutex_};
        if (stopping_ || tasks_.size() >= max_queued_tasks_) {
            return false;
        }
        tasks_.push(std::move(task));
    }
    ready_.notify_one();
    return true;
}

void DatabaseExecutor::workerLoop()
{
    while (true) {
        std::function<void()> task;
        {
            std::unique_lock lock{mutex_};
            ready_.wait(lock, [this] { return stopping_ || !tasks_.empty(); });
            if (stopping_ && tasks_.empty()) {
                return;
            }
            task = std::move(tasks_.front());
            tasks_.pop();
        }
        task();
    }
}

} // namespace hotel::api
