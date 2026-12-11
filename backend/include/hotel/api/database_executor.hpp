#pragma once

#include <condition_variable>
#include <cstddef>
#include <functional>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

namespace hotel::api {

class DatabaseExecutor {
public:
    explicit DatabaseExecutor(std::size_t worker_count, std::size_t max_queued_tasks = 256);
    ~DatabaseExecutor();

    DatabaseExecutor(const DatabaseExecutor&) = delete;
    DatabaseExecutor& operator=(const DatabaseExecutor&) = delete;

    bool submit(std::function<void()> task);

private:
    void workerLoop();

    const std::size_t max_queued_tasks_;
    std::mutex mutex_;
    std::condition_variable ready_;
    std::queue<std::function<void()>> tasks_;
    std::vector<std::thread> workers_;
    bool stopping_{false};
};

} // namespace hotel::api
