#include "lsm_storage_engine.h"
#include <filesystem>
#include <algorithm>

namespace kv {

LSMStorageEngine::LSMStorageEngine(const std::string& data_dir,
                                   size_t memtable_max,
                                   size_t compaction_trigger)
    : data_dir_(data_dir), memtable_max_(memtable_max) {
    std::filesystem::create_directories(data_dir);

    wal_ = std::make_unique<WALWriter>(data_dir + "/wal.log");
    memtable_ = std::make_unique<MemTable>(memtable_max);
    compaction_ = std::make_unique<CompactionManager>(data_dir, compaction_trigger);

    // Load existing SSTables
    for (auto& entry : std::filesystem::directory_iterator(data_dir)) {
        if (entry.path().extension() == ".sst") {
            try {
                auto reader = std::make_shared<SSTableReader>(entry.path().string());
                sstables_.push_back(reader);
                compaction_->add_sstable(reader);
            } catch (...) {}
        }
    }

    // Sort by max sequence (newest first)
    std::sort(sstables_.begin(), sstables_.end(),
        [](const auto& a, const auto& b) {
            return a->max_sequence() > b->max_sequence();
        });

    recover();
}

void LSMStorageEngine::recover() {
    WALWriter::recover(data_dir_ + "/wal.log", [this](const WALEntry& entry) {
        if (entry.type == 0) {
            memtable_->put(entry.key, entry.value, entry.sequence);
        } else {
            memtable_->remove(entry.key, entry.sequence);
        }
    });
}

std::optional<std::string> LSMStorageEngine::get(const std::string& key) {
    std::shared_lock lock(mutex_);

    // Check memtable first
    auto val = memtable_->get(key);
    if (val) return val;

    // Check SSTables (newest first)
    for (auto& sst : sstables_) {
        val = sst->get(key);
        if (val) return val;
    }

    return std::nullopt;
}

bool LSMStorageEngine::put(const std::string& key, const std::string& value) {
    std::unique_lock lock(mutex_);

    uint64_t seq = wal_->append_put(key, value);
    memtable_->put(key, value, seq);

    if (memtable_->should_flush()) {
        flush_memtable();
    }

    return true;
}

bool LSMStorageEngine::remove(const std::string& key) {
    std::unique_lock lock(mutex_);

    uint64_t seq = wal_->append_delete(key);
    memtable_->remove(key, seq);

    if (memtable_->should_flush()) {
        flush_memtable();
    }

    return true;
}

void LSMStorageEngine::flush() {
    std::unique_lock lock(mutex_);
    flush_memtable();
}

void LSMStorageEngine::flush_memtable() {
    if (memtable_->entry_count() == 0) return;

    uint64_t max_seq = 0;
    for (const auto& [key, entry] : memtable_->entries()) {
        if (entry.sequence > max_seq) max_seq = entry.sequence;
    }

    std::string sst_path = data_dir_ + "/sstable_" + std::to_string(max_seq) + ".sst";
    SSTableBuilder builder(sst_path, memtable_->entry_count());

    for (const auto& [key, entry] : memtable_->entries()) {
        builder.add(key, entry.value, entry.sequence, entry.deleted);
    }
    builder.finish();

    auto reader = std::make_shared<SSTableReader>(sst_path);
    sstables_.insert(sstables_.begin(), reader);
    compaction_->add_sstable(reader);

    memtable_->clear();

    // Reset WAL (truncation)
    std::filesystem::remove(data_dir_ + "/wal.log");
    wal_ = std::make_unique<WALWriter>(data_dir_ + "/wal.log");

    maybe_compact();
}

void LSMStorageEngine::maybe_compact() {
    if (compaction_->needs_compaction()) {
        auto result = compaction_->compact();
        if (result) {
            // Rebuild sstables list from compaction manager
            sstables_ = compaction_->sstables();
            std::sort(sstables_.begin(), sstables_.end(),
                [](const auto& a, const auto& b) {
                    return a->max_sequence() > b->max_sequence();
                });
        }
    }
}

} // namespace kv
