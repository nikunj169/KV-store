#pragma once

#include "bloom_filter.h"
#include <string>
#include <vector>
#include <cstdint>
#include <optional>
#include <fstream>

namespace kv {

struct SSTableEntry {
    std::string key;
    std::string value;
    uint64_t sequence;
    bool deleted;
};

struct IndexEntry {
    std::string first_key;
    uint64_t offset;
    uint64_t size;
};

class SSTableBuilder {
public:
    SSTableBuilder(const std::string& filepath, size_t bloom_expected_items);
    void add(const std::string& key, const std::string& value, uint64_t sequence, bool deleted);
    void finish();

private:
    std::string filepath_;
    std::vector<SSTableEntry> entries_;
    BloomFilter bloom_filter_;
};

class SSTableReader {
public:
    explicit SSTableReader(const std::string& filepath);
    ~SSTableReader();

    SSTableReader(const SSTableReader&) = delete;
    SSTableReader& operator=(const SSTableReader&) = delete;

    std::optional<std::string> get(const std::string& key);
    const std::vector<IndexEntry>& index() const { return index_; }
    const std::string& filepath() const { return filepath_; }
    uint64_t max_sequence() const { return max_sequence_; }

private:
    void load_index();
    void load_bloom_filter();

    std::string filepath_;
    std::ifstream file_;
    std::vector<IndexEntry> index_;
    std::unique_ptr<BloomFilter> bloom_filter_;
    uint64_t bloom_offset_{0};
    uint64_t index_offset_{0};
    uint64_t max_sequence_{0};
};

} // namespace kv
