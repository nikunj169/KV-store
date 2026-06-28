#include <gtest/gtest.h>
#include "memtable.h"

using namespace kv;

TEST(MemTableTest, BasicPutGet) {
    MemTable mt;
    mt.put("key1", "value1", 1);
    mt.put("key2", "value2", 2);

    EXPECT_EQ(mt.get("key1").value(), "value1");
    EXPECT_EQ(mt.get("key2").value(), "value2");
}

TEST(MemTableTest, Overwrite) {
    MemTable mt;
    mt.put("key1", "value1", 1);
    mt.put("key1", "value2", 2);

    EXPECT_EQ(mt.get("key1").value(), "value2");
}

TEST(MemTableTest, Delete) {
    MemTable mt;
    mt.put("key1", "value1", 1);
    mt.remove("key1", 2);

    EXPECT_FALSE(mt.get("key1").has_value());
}

TEST(MemTableTest, NonExistentKey) {
    MemTable mt;
    EXPECT_FALSE(mt.get("missing").has_value());
}

TEST(MemTableTest, ShouldFlush) {
    MemTable mt(20); // 20 bytes max
    EXPECT_FALSE(mt.should_flush());

    mt.put("key1", "value1", 1);  // 10 bytes
    EXPECT_FALSE(mt.should_flush());

    mt.put("key2", "value2", 2);  // 20 bytes total
    EXPECT_TRUE(mt.should_flush());
}

TEST(MemTableTest, EntriesSorted) {
    MemTable mt;
    mt.put("c", "3", 3);
    mt.put("a", "1", 1);
    mt.put("b", "2", 2);

    const auto& entries = mt.entries();
    auto it = entries.begin();
    EXPECT_EQ(it->first, "a");
    ++it;
    EXPECT_EQ(it->first, "b");
    ++it;
    EXPECT_EQ(it->first, "c");
}

TEST(MemTableTest, Clear) {
    MemTable mt;
    mt.put("key1", "value1", 1);
    mt.clear();

    EXPECT_EQ(mt.entry_count(), 0u);
    EXPECT_EQ(mt.size_bytes(), 0u);
    EXPECT_FALSE(mt.get("key1").has_value());
}
