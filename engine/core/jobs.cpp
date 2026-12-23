#include "engine/core/jobs.h"

JobSystem::JobSystem(unsigned count) {
    for (unsigned i = 0; i < count; ++i)
        workers.emplace_back([this](std::stop_token stop) { work(stop); });
}

JobSystem::~JobSystem() {
    wait();
    workers.clear();
}

void JobSystem::submit(std::function<void()> job) {
    {
        std::lock_guard lock(mutex);
        jobs.push(std::move(job));
        ++pending;
    }
    wake.notify_one();
}

void JobSystem::wait() {
    std::unique_lock lock(mutex);
    idle.wait(lock, [this] { return pending == 0; });
}

void JobSystem::work(std::stop_token stop) {
    while (true) {
        std::function<void()> job;
        {
            std::unique_lock lock(mutex);
            if (!wake.wait(lock, stop, [this] { return !jobs.empty(); }))
                return;
            job = std::move(jobs.front());
            jobs.pop();
        }
        job();
        std::lock_guard lock(mutex);
        if (--pending == 0)
            idle.notify_all();
    }
}
