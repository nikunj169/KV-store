#pragma once

#include "sstable.h"
#include <string>
#include <vector>
#include <memory>
#include <mutex>

namespace kv {

class CompactionManager {
public:
    explicit CompactionManager(const std::string& data_dir, size_t trigger_count = 4);

    void add_sstable(std::shared_ptr<SSTableReader> sstable);
    bool needs_compaction() const;
    std::shared_ptr<SSTableReader> compact();

    const std::vector<std::shared_ptr<SSTableReader>>& sstables() const;

private:
    std::shared_ptr<SSTableReader> merge_sstables(
        const std::vector<std::shared_ptr<SSTableReader>>& tables);

    std::string data_dir_;
    size_t trigger_count_;
    std::vector<std::shared_ptr<SSTableReader>> sstables_;
    mutable std::mutex mutex_;
    uint64_t next_sstable_id_{0};
};

} // namespace kv
