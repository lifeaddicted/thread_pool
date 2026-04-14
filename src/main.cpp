#include <iostream>
#include <ThreadPool.hpp>

using namespace nzj::util;

int main(int argc, char **argv) {
    ThreadPool threadPool;

    threadPool.Submit([]() {
        std::cout << "task 1" << std::endl;
    });
    return 0;
}
