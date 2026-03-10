#ifndef COMPILER_UTILS_CONCURRENCY_THREADPOOL_HPP_
#define COMPILER_UTILS_CONCURRENCY_THREADPOOL_HPP_

#include <algorithm>
#include <concepts>
#include <condition_variable>
#include <cstddef>
#include <functional>
#include <mutex>
#include <queue>
#include <stop_token>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

class ThreadPool
{
    // TODO: move all func impl to .cpp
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

        ThreadPool(const ThreadPool &)                     = delete;
        auto operator=(const ThreadPool &) -> ThreadPool & = delete;
        ThreadPool(ThreadPool &&)                          = delete;
        auto operator=(ThreadPool &&) -> ThreadPool &      = delete;

        template <std::invocable Task>
        void submit(Task &&task)
        {
            static_assert(std::is_move_constructible_v<std::decay_t<Task>>, "Task must be move-constructible to be stored in the queue");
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
            idle_.wait(lock, [this] -> bool { return pending_ == 0; });
        }

    private:
        void workerLoop(std::stop_token stop);

        std::vector<std::jthread>                   workers_;
        std::queue<std::move_only_function<void()>> tasks_;
        mutable std::mutex                          mutex_;
        std::condition_variable                     taskReady_;
        std::condition_variable                     idle_;
        std::size_t                                 pending_{};
};

#endif /* COMPILER_UTILS_CONCURRENCY_THREADPOOL_HPP_ */
