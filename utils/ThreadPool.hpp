#pragma once

#include <functional>
#include <list>
#include <mutex>
#include <condition_variable>
#include <thread>

namespace nzj::util
{

    /// @brief 任务类型定义
    using Task = std::function<void()>;

    /// @brief 线程池的任务队列
    class TaskQueue {
        std::list<Task> que_;

        public:
            bool Empty() const { return que_.empty(); }

            Task PopTask();
            bool PushTask();
    };

    class ThreadPool {
        /// @brief 任务队列及同步机制
        std::mutex mu_;
        std::condition_variable cv_;
        TaskQueue taskQue_;
        bool stopping_;
        bool accepting_;

        /// @brief 线程池
        std::list<std::thread> threads_;
        const int MAX_THREADS = 8;

        public:
            ThreadPool(int threadNum=4);
            ~ThreadPool();

            int Workers() const { return threads_.size(); }

            template<class F, class... Args>
            bool Submit(F&& fn, Args... args);

            void ShutDown();
    };

}
