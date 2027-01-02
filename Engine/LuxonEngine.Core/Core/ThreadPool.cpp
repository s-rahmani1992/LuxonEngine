#include "ThreadPool.h"

namespace LuxonEngine {
    ThreadPool::ThreadPool(size_t numThreads)
    {
        for (size_t i{ 0 }; i < numThreads; ++i) {
            workers.emplace_back([this] {
                while (true) {
                    std::function<void()> task;

                    {
                        std::unique_lock<std::mutex> lock{ queueMutex };
                        cv.wait(lock, [this] { return stop || !tasks.empty(); });

                        if (stop && tasks.empty()) {
                            return;
                        }

                        task = std::move(tasks.front());
                        tasks.pop();
                    }

                    task();

                    {
                        std::lock_guard<std::mutex> lock{ queueMutex };
                        if (--pendingTasks == 0) {
                            completionCV.notify_all();
                        }
                    }
                }
                });
        }
    }

    ThreadPool::~ThreadPool()
    {
        {
            std::lock_guard<std::mutex> lock{ queueMutex };
            stop = true;
        }
        cv.notify_all();

        for (auto& worker : workers) {
            worker.join();
        }
    }

    void ThreadPool::SubmitWork(std::function<void()> task)
    {
        {
            std::lock_guard<std::mutex> lock{ queueMutex };
            tasks.push(std::move(task));
            ++pendingTasks;
        }
        cv.notify_one();
    }
    void ThreadPool::WaitForCompletion()
    {
        std::unique_lock<std::mutex> lock(queueMutex);
        completionCV.wait(lock, [this] { return pendingTasks == 0; });
    }
}