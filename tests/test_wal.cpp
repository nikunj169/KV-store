#include <gtest/gtest.h>
#include "wal.h"
#include <filesystem>
#include <cstdio>

using namespace kv;

class WALTest : public ::testing::Test {
protected:
    std::string test_path = "/tmp/test_wal_" + std::to_string(rand()) + ".log";

    void SetUp() override {
        std::remove(test_path.c_str());
    }

    void TearDown() override {
        std::remove(test_path.c_str());
    }
};

TEST_F(WALTest, AppendAndRecover) {
    {
        WALWriter wal(test_path);
        wal.append_put("key1", "value1");
        wal.append_put("key2", "value2");
        wal.append_delete("key1");
    }

    std::vector<WALEntry> entries;
    WALWriter::recover(test_path, [&](const WALEntry& e) {
        entries.push_back(e);
    });

    ASSERT_EQ(entries.size(), 3u);
    EXPECT_EQ(entries[0].key, "key1");
    EXPECT_EQ(entries[0].value, "value1");
    EXPECT_EQ(entries[0].type, 0u); // PUT
    EXPECT_EQ(entries[1].key, "key2");
    EXPECT_EQ(entries[1].value, "value2");
    EXPECT_EQ(entries[2].key, "key1");
    EXPECT_EQ(entries[2].type, 1u); // DELETE
}

TEST_F(WALTest, SequenceNumbers) {
    WALWriter wal(test_path);
    EXPECT_EQ(wal.append_put("a", "1"), 1u);
    EXPECT_EQ(wal.append_put("b", "2"), 2u);
    EXPECT_EQ(wal.append_delete("c"), 3u);
    EXPECT_EQ(wal.next_sequence(), 4u);
}

TEST_F(WALTest, RecoveryContinuesSequence) {
    {
        WALWriter wal(test_path);
        wal.append_put("a", "1");
        wal.append_put("b", "2");
    }

    WALWriter wal2(test_path);
    EXPECT_EQ(wal2.next_sequence(), 3u);
    EXPECT_EQ(wal2.append_put("c", "3"), 3u);
}

TEST_F(WALTest, EmptyFileRecovery) {
    std::vector<WALEntry> entries;
    WALWriter::recover("/tmp/nonexistent_wal.log", [&](const WALEntry& e) {
        entries.push_back(e);
    });
    EXPECT_TRUE(entries.empty());
}
