#include "Utils/Concurrency/ThreadPool.hpp"
#include <algorithm>
#include <functional>
#include <mutex>
#include <stop_token>
#include <utility>

ThreadPool::ThreadPool(std::size_t threadCount)
{
    workers_.reserve(threadCount);
    for (std::size_t i = 0; i < threadCount; ++i)
    {
        workers_.emplace_back([this](const std::stop_token &stop) -> void { workerLoop(stop); });
    }
}

ThreadPool::~ThreadPool()
{
    waitAll();
    std::ranges::for_each(workers_, &std::jthread::request_stop);
    taskReady_.notify_all();
    std::ranges::for_each(workers_, &std::jthread::join);
}

void ThreadPool::waitAll()
{
    std::unique_lock lock(mutex_);
    idle_.wait(lock, [this] -> bool { return pending_ == 0; });
}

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
