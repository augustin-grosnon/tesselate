#include "tesselate/Utils/Concurrency/ThreadPool.hpp"

#include <algorithm>
#include <cassert>
#include <cstddef>
#include <functional>
#include <mutex>
#include <stop_token>
#include <thread>
#include <utility>

ThreadPool::ThreadPool(
    std::size_t threadCount
)
{
    assert(threadCount > 0 && "ThreadPool must be created with at least one worker thread");
    workers_.reserve(threadCount);
    for (std::size_t i = 0; i < threadCount; ++i)
    {
        workers_.emplace_back([this](const std::stop_token& stop) -> void { workerLoop(stop); });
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
    assert(pending_ == 0 && "ThreadPool waitAll must only return once no tasks are pending");
}

void ThreadPool::workerLoop(
    const std::stop_token stop
)
{
    while (true)
    {
        std::move_only_function<void()> task;
        {
            std::unique_lock lock(mutex_);
            taskReady_.wait(lock, [this, &stop] -> bool {
                return !tasks_.empty() || stop.stop_requested();
            });
            if (tasks_.empty())
            {
                return;
            }
            task = std::move(tasks_.front());
            tasks_.pop();
        }
        std::invoke(std::move(task));
        {
            const std::scoped_lock lock(mutex_);
            assert(
                pending_ > 0 &&
                "ThreadPool pending task count must stay positive while completing a task"
            );
            if (--pending_ == 0)
            {
                idle_.notify_all();
            }
        }
    }
}
