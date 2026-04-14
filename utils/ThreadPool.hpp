#pragma once

#include <functional>
#include <list>
#include <mutex>
#include <condition_variable>
#include <thread>
#include <future>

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
            bool PushTask(Task task);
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

            enum SubmitStatus{
                    Success,
                    Fail,
            };
            /**
             * @brief   任务提交返回结果
             * 
             *          status: 提交结果状态码. fut: 异步任务使用future返回结果
             */
            template<class Res>
            struct SubmitRes {
                SubmitStatus status{Fail};
                std::future<Res> fut;

                // 可聚合初始化
                // SubmitRes() = default;
                // SubmitRes(SubmitStatus s, std::future<Res> f) : status(s), fut(std::move(f)) {}
            };

            template<class F, class... Args>
            SubmitRes<std::invoke_result_t<F, Args...>> Submit(F&& fn, Args&&... args);

            void ShutDown();
    };

    template <class F, class... Args>
    inline ThreadPool::SubmitRes<std::invoke_result_t<F, Args...>> ThreadPool::Submit(F &&fn, Args&&... args)
    {
        //⚠️packaged_task的模板参数是函数签名, 先将fn和args...绑定成无参可调用对象
        using Res = std::invoke_result_t<F, Args...>;
        std::lock_guard l(mu_);
        if (!accepting_)
            return SubmitRes<std::invoke_result_t<F, Args...>>();

        // ❌错误1: std::forward需要模板参数
        // auto task = std::make_shared<std::packaged_task<F, Args...>>(std::forward(fn), std::forward(args)...);

        // ❌错误2: packaged_task的模板参数是函数签名
        // auto task = std::make_shared<std::packaged_task<F, Args...>>(std::forward<F>(fn), std::forward<Args>(args)...);

        auto task = std::make_shared<std::packaged_task<Res()>>(std::forward<F>(fn), std::forward<Args>(args)...);

        taskQue_.PushTask([task]() { (*task)(); });//⚠️使用lambda封装task, 进行类型擦除. 统一为Task类型

        cv_.notify_one();//⚠️通知一个工作线程取任务(居然给忘了！！！)

        return SubmitRes<std::invoke_result_t<F, Args...>>{Success, task->get_future()};
    }

}
