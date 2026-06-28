#include "thread_pool.h"
#include <cstdio>

namespace kv {

ThreadPool::ThreadPool(size_t num_threads, size_t max_queue_size)
    : max_queue_size_(max_queue_size) {
    workers_.reserve(num_threads);
    for (size_t i = 0; i < num_threads; ++i) {
        workers_.emplace_back([this] { worker_loop(); });
    }
}

ThreadPool::~ThreadPool() {
    shutdown();
}

void ThreadPool::submit(Task task) {
    {
        std::unique_lock lock(mutex_);
        not_full_.wait(lock, [this] {
            return task_queue_.size() < max_queue_size_ || shutdown_;
        });
        if (shutdown_) return;
        task_queue_.push(std::move(task));
    }
    not_empty_.notify_one();
}

void ThreadPool::shutdown() {
    {
        std::unique_lock lock(mutex_);
        if (shutdown_) return;
        shutdown_ = true;
    }
    not_empty_.notify_all();
    not_full_.notify_all();
    for (auto& t : workers_) {
        if (t.joinable()) t.join();
    }
}

size_t ThreadPool::pending_count() const {
    std::unique_lock lock(mutex_);
    return task_queue_.size();
}

size_t ThreadPool::thread_count() const {
    return workers_.size();
}

void ThreadPool::worker_loop() {
    while (true) {
        Task task;
        {
            std::unique_lock lock(mutex_);
            not_empty_.wait(lock, [this] {
                return !task_queue_.empty() || shutdown_;
            });
            if (shutdown_ && task_queue_.empty()) return;
            task = std::move(task_queue_.front());
            task_queue_.pop();
        }
        not_full_.notify_one();
        try {
            task();
        } catch (const std::exception& e) {
            fprintf(stderr, "Worker exception: %s\n", e.what());
        } catch (...) {
            fprintf(stderr, "Worker unknown exception\n");
        }
    }
}

} // namespace kv
