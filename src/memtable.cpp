#include "memtable.h"

namespace kv {

MemTable::MemTable(size_t max_size_bytes) : max_size_bytes_(max_size_bytes) {}

std::optional<std::string> MemTable::get(const std::string& key) const {
    std::shared_lock lock(mutex_);
    auto it = data_.find(key);
    if (it == data_.end()) return std::nullopt;
    if (it->second.deleted) return std::nullopt;
    return it->second.value;
}

void MemTable::put(const std::string& key, const std::string& value, uint64_t sequence) {
    std::unique_lock lock(mutex_);
    auto it = data_.find(key);
    if (it != data_.end()) {
        current_size_bytes_ -= key.size();
        current_size_bytes_ -= it->second.value.size();
    }
    data_[key] = {value, sequence, false};
    current_size_bytes_ += key.size() + value.size();
}

void MemTable::remove(const std::string& key, uint64_t sequence) {
    std::unique_lock lock(mutex_);
    auto it = data_.find(key);
    if (it != data_.end()) {
        current_size_bytes_ -= it->second.value.size();
    }
    data_[key] = {"", sequence, true};
    current_size_bytes_ += key.size();
}

bool MemTable::should_flush() const {
    std::shared_lock lock(mutex_);
    return current_size_bytes_ >= max_size_bytes_;
}

size_t MemTable::size_bytes() const {
    std::shared_lock lock(mutex_);
    return current_size_bytes_;
}

size_t MemTable::entry_count() const {
    std::shared_lock lock(mutex_);
    return data_.size();
}

const std::map<std::string, MemTableEntry>& MemTable::entries() const {
    return data_;
}

void MemTable::clear() {
    std::unique_lock lock(mutex_);
    data_.clear();
    current_size_bytes_ = 0;
}

} // namespace kv
