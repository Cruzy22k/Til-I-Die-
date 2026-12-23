#pragma once
#include <condition_variable>
#include <functional>
#include <mutex>
#include <queue>
#include <thread>
#include <vector>

class JobSystem {
public:
    explicit JobSystem(unsigned count);
    ~JobSystem();
    void submit(std::function<void()> job);
    void wait();

private:
    void work(std::stop_token stop);

    std::queue<std::function<void()>> jobs;
    std::mutex mutex;
    std::condition_variable_any wake;
    std::condition_variable idle;
    int pending = 0;
    std::vector<std::jthread> workers;
};
