#ifndef COMPILER_UTILS_THREADPOOL_HPP_
#define COMPILER_UTILS_THREADPOOL_HPP_

#include <algorithm>
#include <concepts>
#include <condition_variable>
#include <cstddef>
#include <functional>
#include <mutex>
#include <queue>
#include <stop_token>
#include <thread>
#include <utility>
#include <vector>

class ThreadPool
{
    public:
        explicit ThreadPool(std::size_t threadCount = std::max(std::size_t{1}, std::size_t{std::thread::hardware_concurrency()}))
        {
            workers_.reserve(threadCount);
            for (std::size_t i = 0; i < threadCount; ++i)
            {
                workers_.emplace_back([this](const std::stop_token &stop) -> void { workerLoop(stop); });
            }
        }

        ~ThreadPool()
        {
            waitAll();
            std::ranges::for_each(workers_, &std::jthread::request_stop);
            taskReady_.notify_all();
            std::ranges::for_each(workers_, &std::jthread::join);
        }

        ThreadPool(const ThreadPool &) = delete;
        auto operator=(const ThreadPool &) -> ThreadPool & = delete;
        ThreadPool(ThreadPool &&) = delete;
        auto operator=(ThreadPool &&) -> ThreadPool & = delete;

        template <std::invocable Task>
        void submit(Task &&task)
        {
            {
                std::scoped_lock lock(mutex_);
                tasks_.emplace(std::forward<Task>(task));
                ++pending_;
            }
            taskReady_.notify_one();
        }

        void waitAll()
        {
            std::unique_lock lock(mutex_);
            idle_.wait(lock, [this] { return pending_ == 0; });
        }

    private:
        void workerLoop(const std::stop_token stop) // TODO: move to a .cpp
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

        std::vector<std::jthread> workers_;
        std::queue<std::move_only_function<void()>> tasks_;
        mutable std::mutex mutex_;
        std::condition_variable taskReady_;
        std::condition_variable idle_;
        std::size_t pending_{};
};

#endif /* COMPILER_UTILS_THREADPOOL_HPP_ */
