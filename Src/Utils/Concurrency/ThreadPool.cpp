#include "Utils/Concurrency/ThreadPool.hpp"
#include <functional>
#include <mutex>
#include <stop_token>
#include <utility>

void ThreadPool::workerLoop(const std::stop_token stop)
{
    while (true)
    {
        std::move_only_function<void()> task;
        {
            std::unique_lock lock(mutex_);
            taskReady_.wait(lock, [this, &stop] -> bool { return !tasks_.empty() || stop.stop_requested(); });
            if (tasks_.empty()) { return; }
            task = std::move(tasks_.front());
            tasks_.pop();
        }
        std::invoke(std::move(task));
        {
            std::scoped_lock lock(mutex_);
            if (--pending_ == 0) { idle_.notify_all(); }
        }
    }
}
