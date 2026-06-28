#include "compaction.h"
#include <algorithm>
#include <filesystem>

namespace kv {

CompactionManager::CompactionManager(const std::string& data_dir, size_t trigger_count)
    : data_dir_(data_dir), trigger_count_(trigger_count) {}

void CompactionManager::add_sstable(std::shared_ptr<SSTableReader> sstable) {
    std::lock_guard lock(mutex_);
    sstables_.push_back(std::move(sstable));
}

bool CompactionManager::needs_compaction() const {
    std::lock_guard lock(mutex_);
    return sstables_.size() >= trigger_count_;
}

const std::vector<std::shared_ptr<SSTableReader>>& CompactionManager::sstables() const {
    return sstables_;
}

std::shared_ptr<SSTableReader> CompactionManager::compact() {
    std::lock_guard lock(mutex_);

    if (sstables_.size() < trigger_count_) return nullptr;

    // Take the oldest N SSTables
    std::vector<std::shared_ptr<SSTableReader>> to_compact;
    for (size_t i = 0; i < trigger_count_ && i < sstables_.size(); i++) {
        to_compact.push_back(sstables_[i]);
    }

    auto result = merge_sstables(to_compact);

    // Remove compacted tables from list, add new one
    sstables_.erase(sstables_.begin(), sstables_.begin() + trigger_count_);
    sstables_.insert(sstables_.begin(), result);

    return result;
}

std::shared_ptr<SSTableReader> CompactionManager::merge_sstables(
    const std::vector<std::shared_ptr<SSTableReader>>& tables) {

    // Collect all entries from all tables
    std::vector<SSTableEntry> all_entries;

    for (auto& table : tables) {
        const auto& index = table->index();
        for (const auto& ie : index) {
            std::ifstream file(table->filepath(), std::ios::binary);
            file.seekg(ie.offset);

            uint64_t remaining = ie.size;
            while (remaining > 0 && file.good()) {
                uint32_t k_len, v_len;
                uint64_t seq;
                uint8_t del_flag;

                file.read(reinterpret_cast<char*>(&k_len), sizeof(uint32_t));
                file.read(reinterpret_cast<char*>(&v_len), sizeof(uint32_t));
                file.read(reinterpret_cast<char*>(&seq), sizeof(uint64_t));
                file.read(reinterpret_cast<char*>(&del_flag), sizeof(uint8_t));

                SSTableEntry entry;
                entry.key.resize(k_len);
                entry.value.resize(v_len);
                entry.sequence = seq;
                entry.deleted = del_flag != 0;

                file.read(entry.key.data(), k_len);
                file.read(entry.value.data(), v_len);

                size_t entry_size = sizeof(uint32_t) * 2 + sizeof(uint64_t) +
                                   sizeof(uint8_t) + k_len + v_len;
                remaining -= entry_size;

                all_entries.push_back(std::move(entry));
            }
        }
    }

    // Sort by key, then by sequence (descending) so latest wins
    std::sort(all_entries.begin(), all_entries.end(),
        [](const SSTableEntry& a, const SSTableEntry& b) {
            if (a.key != b.key) return a.key < b.key;
            return a.sequence > b.sequence;
        });

    // Deduplicate: keep only latest entry per key
    std::vector<SSTableEntry> deduped;
    for (size_t i = 0; i < all_entries.size(); i++) {
        if (i == 0 || all_entries[i].key != all_entries[i - 1].key) {
            deduped.push_back(std::move(all_entries[i]));
        }
    }

    // Build new SSTable
    std::string new_path = data_dir_ + "/sstable_" + std::to_string(next_sstable_id_++) + ".sst";
    SSTableBuilder builder(new_path, deduped.size());
    for (const auto& entry : deduped) {
        builder.add(entry.key, entry.value, entry.sequence, entry.deleted);
    }
    builder.finish();

    // Delete old SSTables
    for (auto& table : tables) {
        std::filesystem::remove(table->filepath());
    }

    return std::make_shared<SSTableReader>(new_path);
}

} // namespace kv
