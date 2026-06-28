#include <gtest/gtest.h>
#include "thread_pool.h"
#include <atomic>
#include <chrono>

using namespace kv;

TEST(ThreadPoolTest, BasicSubmit) {
    ThreadPool pool(4);
    std::atomic<int> counter{0};

    for (int i = 0; i < 10; i++) {
        pool.submit([&counter] { counter++; });
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(100));
    EXPECT_EQ(counter.load(), 10);
}

TEST(ThreadPoolTest, ConcurrentExecution) {
    ThreadPool pool(4);
    std::atomic<int> max_concurrent{0};
    std::atomic<int> current{0};

    for (int i = 0; i < 20; i++) {
        pool.submit([&]() {
            current++;
            int c = current.load();
            int expected;
            do {
                expected = max_concurrent.load();
            } while (c > expected && !max_concurrent.compare_exchange_weak(expected, c));

            std::this_thread::sleep_for(std::chrono::milliseconds(10));
            current--;
        });
    }

    std::this_thread::sleep_for(std::chrono::milliseconds(500));
    EXPECT_GE(max_concurrent.load(), 2); // At least 2 concurrent tasks
}

TEST(ThreadPoolTest, GracefulShutdown) {
    std::atomic<int> counter{0};
    {
        ThreadPool pool(4);
        for (int i = 0; i < 100; i++) {
            pool.submit([&counter] {
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
                counter++;
            });
        }
    } // destructor calls shutdown

    EXPECT_EQ(counter.load(), 100);
}

TEST(ThreadPoolTest, TaskReturnsResult) {
    ThreadPool pool(2);
    auto future = std::async(std::launch::async, [&pool] {
        std::promise<int> promise;
        auto result = promise.get_future();
        pool.submit([&promise] { promise.set_value(42); });
        return result.get();
    });

    EXPECT_EQ(future.get(), 42);
}

TEST(ThreadPoolTest, ThreadCount) {
    ThreadPool pool(4);
    EXPECT_EQ(pool.thread_count(), 4u);
}
