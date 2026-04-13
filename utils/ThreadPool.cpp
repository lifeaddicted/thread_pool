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

ThreadPool::ThreadPool(int threadNum)
{
    threadNum = (threadNum >= MAX_THREADS) ? MAX_THREADS : threadNum;
    for(int i{0}; i < threadNum; ++i) {
        threads_.emplace_back([this]() {
            while(working_) {//⚠️需要在此之前初始化为true, 否则导致线程直接退出
                std::unique_lock l(mu_);
                cv_.wait(l, [this]() {
                    // return taskQue_.Empty();❌崩溃写法, 注意这里定义的是Pred, !Pred才会继续等待
                    return !taskQue_.Empty();
                });

                auto task = taskQue_.PopTask();
                task();
            }
        });
    }
    // working_ = true;
    std::cout << "[ThreadPool] starting! threadNum=" << threadNum << std::endl;
}

ThreadPool::~ThreadPool()
{
    for(auto it = threads_.begin(); it != threads_.end(); ++it) {
        if(it->joinable())
            // it->join();❌这里不join, 导致main函数直接返回, 导致程序终止
            it->join();
    }
}

}
