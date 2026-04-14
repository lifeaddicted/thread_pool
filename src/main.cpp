#include <iostream>
#include <ThreadPool.hpp>

using namespace nzj::util;

int main(int argc, char **argv) {
    ThreadPool threadPool;

    threadPool.Submit([]() {
        std::cout << "task 1" << std::endl;
    });
    auto res = threadPool.Submit([]() {
        std::cout << "task 2: return 2" << std::endl;
        return 2;
    });
    if (res.status == ThreadPool::Success) {
        if (res.fut.valid())
            std::cout << res.fut.get() << std::endl;
    }
    return 0;
}
