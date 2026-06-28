#include <gtest/gtest.h>
#include "sstable.h"
#include <filesystem>
#include <cstdio>

using namespace kv;

class SSTableTest : public ::testing::Test {
protected:
    std::string test_path = "/tmp/test_sstable_" + std::to_string(rand()) + ".sst";

    void SetUp() override {
        std::remove(test_path.c_str());
    }

    void TearDown() override {
        std::remove(test_path.c_str());
    }
};

TEST_F(SSTableTest, BuildAndRead) {
    {
        SSTableBuilder builder(test_path, 100);
        builder.add("apple", "red", 1, false);
        builder.add("banana", "yellow", 2, false);
        builder.add("cherry", "dark_red", 3, false);
        builder.finish();
    }

    SSTableReader reader(test_path);
    EXPECT_EQ(reader.get("apple").value(), "red");
    EXPECT_EQ(reader.get("banana").value(), "yellow");
    EXPECT_EQ(reader.get("cherry").value(), "dark_red");
    EXPECT_FALSE(reader.get("missing").has_value());
}

TEST_F(SSTableTest, BloomFilterOptimization) {
    {
        SSTableBuilder builder(test_path, 100);
        for (int i = 0; i < 100; i++) {
            builder.add("key_" + std::to_string(i), "val_" + std::to_string(i), i, false);
        }
        builder.finish();
    }

    SSTableReader reader(test_path);
    // Existing keys should be found
    EXPECT_EQ(reader.get("key_0").value(), "val_0");
    EXPECT_EQ(reader.get("key_50").value(), "val_50");
    EXPECT_EQ(reader.get("key_99").value(), "val_99");
}

TEST_F(SSTableTest, DeletedEntries) {
    {
        SSTableBuilder builder(test_path, 100);
        builder.add("key1", "value1", 1, false);
        builder.add("key1", "", 2, true); // tombstone
        builder.finish();
    }

    SSTableReader reader(test_path);
    EXPECT_FALSE(reader.get("key1").has_value());
}

TEST_F(SSTableTest, SortedKeys) {
    {
        SSTableBuilder builder(test_path, 100);
        builder.add("z", "last", 3, false);
        builder.add("a", "first", 1, false);
        builder.add("m", "middle", 2, false);
        builder.finish();
    }

    SSTableReader reader(test_path);
    EXPECT_EQ(reader.get("a").value(), "first");
    EXPECT_EQ(reader.get("m").value(), "middle");
    EXPECT_EQ(reader.get("z").value(), "last");
}

TEST_F(SSTableTest, MaxSequence) {
    {
        SSTableBuilder builder(test_path, 100);
        builder.add("a", "1", 10, false);
        builder.add("b", "2", 25, false);
        builder.add("c", "3", 15, false);
        builder.finish();
    }

    SSTableReader reader(test_path);
    EXPECT_EQ(reader.max_sequence(), 25u);
}
