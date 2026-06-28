#pragma once

#include "storage_engine.h"
#include "wal.h"
#include "memtable.h"
#include "sstable.h"
#include "compaction.h"
#include "lru_cache.h"
#include <memory>
#include <vector>
#include <string>
#include <shared_mutex>

namespace kv {

class LSMStorageEngine : public IStorageEngine {
public:
    explicit LSMStorageEngine(const std::string& data_dir,
                              size_t memtable_max = 4 * 1024 * 1024,
                              size_t compaction_trigger = 4);

    std::optional<std::string> get(const std::string& key) override;
    bool put(const std::string& key, const std::string& value) override;
    bool remove(const std::string& key) override;
    void flush() override;

    void recover();

private:
    void flush_memtable();
    void maybe_compact();

    std::string data_dir_;
    std::unique_ptr<WALWriter> wal_;
    std::unique_ptr<MemTable> memtable_;
    std::vector<std::shared_ptr<SSTableReader>> sstables_;
    std::unique_ptr<CompactionManager> compaction_;
    mutable std::shared_mutex mutex_;
    size_t memtable_max_;
};

} // namespace kv
