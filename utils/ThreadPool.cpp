#include "ThreadPool.hpp"
#include <iostream>

namespace nzj::util
{

Task TaskQueue::PopTask()
{
    Task task{std::move(que_.front())};
    que_.pop_front();
    return task;
}

bool TaskQueue::PushTask(Task task)
{
    que_.emplace_back(task);
    return true;
}

ThreadPool::ThreadPool(int threadNum)
{
    threadNum = (threadNum >= MAX_THREADS) ? MAX_THREADS : threadNum;
    //状态初始化
    stopping_ = false;
    accepting_ = true;

    for(int i{0}; i < threadNum; ++i) {
        threads_.emplace_back([this]() {
            // while(working_) {//⚠️需要在此之前初始化为true, 否则导致线程直接退出
            //     std::unique_lock l(mu_);
            //     cv_.wait(l, [this]() {
            //         // return taskQue_.Empty();❌崩溃写法, 注意这里定义的是Pred, !Pred才会继续等待
            //         return !taskQue_.Empty();
            //     });

            //     auto task = taskQue_.PopTask();
            //     task();
            // }

            for(;;) {
                Task task;
                {
                    std::unique_lock l(mu_);
                    cv_.wait(l, [this]() {
                        return stopping_ || !taskQue_.Empty();  //⚠️唤醒条件！！！
                    });

                    if(stopping_ && taskQue_.Empty())   //优雅退出条件
                        return;
                    
                    task = taskQue_.PopTask();
                }
                task(); //⚠️细节: 任务不要放在临界区中
            }
        });
    }
    // working_ = true;
    std::cout << "[ThreadPool] starting! threadNum=" << threadNum << std::endl;
}

ThreadPool::~ThreadPool()
{
    ShutDown();
}

void ThreadPool::ShutDown()
{
    {
        std::lock_guard l(mu_);
        if (!accepting_ && stopping_)   //⚠️防止二次关闭
            return;

        accepting_ = false;
        stopping_ = true;
    }

    cv_.notify_all();
    // for(auto it = threads_.begin(); it != threads_.end(); ++it) {
    //     if(it->joinable())
    //         // it->join();❌这里不join, 导致main函数直接返回, 导致程序终止
    //         it->join();
    // }
    for (auto& t : threads_) {
        if (t.joinable())
            t.join();
    }
}

}
