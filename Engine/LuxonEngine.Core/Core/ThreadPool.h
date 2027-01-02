#pragma once

#include <thread>
#include <queue>
#include <mutex>
#include <condition_variable>
#include <functional>
#include <vector>
#include "../export.h"
#include "../BasicTypes.h"

namespace LuxonEngine {

	class LUXON_CORE_API ThreadPool {
	public:
		ThreadPool(const ThreadPool&) = delete;
		ThreadPool& operator=(const ThreadPool&) = delete;
		ThreadPool(size_t numThreads);
		~ThreadPool();

		void SubmitWork(std::function<void()> task);
		void WaitForCompletion();

	private:
		std::vector<std::thread> workers;
		std::queue<std::function<void()>> tasks;
		std::mutex queueMutex;
		std::condition_variable cv;
		std::condition_variable completionCV;
		bool stop{ false };
		UInt32 pendingTasks = 0;
	
	};
}