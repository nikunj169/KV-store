#include <gtest/gtest.h>
#include "bloom_filter.h"

using namespace kv;

TEST(BloomFilterTest, BasicInsertLookup) {
    BloomFilter bf(100);
    bf.add("hello");
    bf.add("world");

    EXPECT_TRUE(bf.possibly_contains("hello"));
    EXPECT_TRUE(bf.possibly_contains("world"));
    EXPECT_FALSE(bf.possibly_contains("missing"));
}

TEST(BloomFilterTest, FalsePositiveRate) {
    constexpr int NUM_ITEMS = 1000;
    constexpr int NUM_QUERIES = 10000;
    double fp_rate = 0.01;

    BloomFilter bf(NUM_ITEMS, fp_rate);

    for (int i = 0; i < NUM_ITEMS; i++) {
        bf.add("item_" + std::to_string(i));
    }

    int false_positives = 0;
    for (int i = 0; i < NUM_QUERIES; i++) {
        std::string query = "absent_" + std::to_string(i);
        if (bf.possibly_contains(query)) {
            false_positives++;
        }
    }

    double actual_fp = static_cast<double>(false_positives) / NUM_QUERIES;
    EXPECT_LT(actual_fp, 0.05); // Allow generous margin
}

TEST(BloomFilterTest, SerializeDeserialize) {
    BloomFilter bf(100);
    bf.add("test_key");
    bf.add("another_key");

    auto data = bf.serialize();
    auto bf2 = BloomFilter::deserialize(data.data(), data.size());

    EXPECT_TRUE(bf2.possibly_contains("test_key"));
    EXPECT_TRUE(bf2.possibly_contains("another_key"));
    EXPECT_FALSE(bf2.possibly_contains("missing"));
}

TEST(BloomFilterTest, EmptyFilter) {
    BloomFilter bf(100);
    EXPECT_FALSE(bf.possibly_contains("anything"));
}

TEST(BloomFilterTest, AllInsertedFound) {
    BloomFilter bf(10000);
    for (int i = 0; i < 1000; i++) {
        bf.add("key_" + std::to_string(i));
    }
    for (int i = 0; i < 1000; i++) {
        EXPECT_TRUE(bf.possibly_contains("key_" + std::to_string(i)));
    }
}
