#pragma once

#include <string>
#include <map>
#include <shared_mutex>
#include <optional>
#include <cstdint>

namespace kv {

struct MemTableEntry {
    std::string value;
    uint64_t sequence;
    bool deleted;
};

class MemTable {
public:
    explicit MemTable(size_t max_size_bytes = 4 * 1024 * 1024);

    std::optional<std::string> get(const std::string& key) const;
    void put(const std::string& key, const std::string& value, uint64_t sequence);
    void remove(const std::string& key, uint64_t sequence);

    bool should_flush() const;
    size_t size_bytes() const;
    size_t entry_count() const;

    const std::map<std::string, MemTableEntry>& entries() const;

    void clear();

private:
    std::map<std::string, MemTableEntry> data_;
    mutable std::shared_mutex mutex_;
    size_t current_size_bytes_{0};
    size_t max_size_bytes_;
};

} // namespace kv
