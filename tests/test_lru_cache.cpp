#include <gtest/gtest.h>
#include "lru_cache.h"
#include <thread>
#include <vector>

using namespace kv;

TEST(LRUCacheTest, BasicPutGet) {
    LRUCache cache(3);
    cache.put("a", "1");
    cache.put("b", "2");
    cache.put("c", "3");

    EXPECT_EQ(cache.get("a").value(), "1");
    EXPECT_EQ(cache.get("b").value(), "2");
    EXPECT_EQ(cache.get("c").value(), "3");
}

TEST(LRUCacheTest, Eviction) {
    LRUCache cache(2);
    cache.put("a", "1");
    cache.put("b", "2");
    cache.put("c", "3"); // evicts "a"

    EXPECT_FALSE(cache.get("a").has_value());
    EXPECT_EQ(cache.get("b").value(), "2");
    EXPECT_EQ(cache.get("c").value(), "3");
}

TEST(LRUCacheTest, AccessPromotesToMRU) {
    LRUCache cache(2);
    cache.put("a", "1");
    cache.put("b", "2");
    cache.get("a"); // promote "a" to MRU
    cache.put("c", "3"); // evicts "b" (LRU)

    EXPECT_EQ(cache.get("a").value(), "1");
    EXPECT_FALSE(cache.get("b").has_value());
    EXPECT_EQ(cache.get("c").value(), "3");
}

TEST(LRUCacheTest, UpdateExistingKey) {
    LRUCache cache(2);
    cache.put("a", "1");
    cache.put("a", "updated");
    EXPECT_EQ(cache.get("a").value(), "updated");
    EXPECT_EQ(cache.size(), 1u);
}

TEST(LRUCacheTest, Remove) {
    LRUCache cache(3);
    cache.put("a", "1");
    EXPECT_TRUE(cache.remove("a"));
    EXPECT_FALSE(cache.get("a").has_value());
    EXPECT_FALSE(cache.remove("nonexistent"));
}

TEST(LRUCacheTest, GetMissReturnsNullopt) {
    LRUCache cache(3);
    EXPECT_FALSE(cache.get("missing").has_value());
}

TEST(LRUCacheTest, EvictionCallback) {
    std::vector<std::pair<std::string, std::string>> evicted;
    LRUCache cache(2);
    cache.set_eviction_callback([&](const std::string& k, const std::string& v) {
        evicted.push_back({k, v});
    });

    cache.put("a", "1");
    cache.put("b", "2");
    cache.put("c", "3"); // evicts "a"

    ASSERT_EQ(evicted.size(), 1u);
    EXPECT_EQ(evicted[0].first, "a");
    EXPECT_EQ(evicted[0].second, "1");
}

TEST(LRUCacheTest, ConcurrentAccess) {
    LRUCache cache(1000);
    constexpr int NUM_THREADS = 8;
    constexpr int OPS_PER_THREAD = 1000;

    std::vector<std::thread> writers;
    for (int t = 0; t < NUM_THREADS; t++) {
        writers.emplace_back([&cache, t]() {
            for (int i = 0; i < OPS_PER_THREAD; i++) {
                std::string key = "key_" + std::to_string(t) + "_" + std::to_string(i);
                cache.put(key, "val_" + std::to_string(i));
            }
        });
    }

    std::vector<std::thread> readers;
    for (int t = 0; t < NUM_THREADS; t++) {
        readers.emplace_back([&cache]() {
            for (int i = 0; i < OPS_PER_THREAD; i++) {
                cache.get("key_0_" + std::to_string(i));
            }
        });
    }

    for (auto& t : writers) t.join();
    for (auto& t : readers) t.join();

    // Should not crash — that's the main test for concurrent access
    EXPECT_TRUE(cache.size() <= 1000);
}

TEST(LRUCacheTest, Clear) {
    LRUCache cache(3);
    cache.put("a", "1");
    cache.put("b", "2");
    cache.clear();
    EXPECT_EQ(cache.size(), 0u);
    EXPECT_FALSE(cache.get("a").has_value());
}
