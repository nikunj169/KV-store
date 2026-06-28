#include "storage_engine.h"
#include <shared_mutex>

namespace kv {

std::optional<std::string> InMemoryStorageEngine::get(const std::string& key) {
    std::shared_lock lock(mutex_);
    auto it = data_.find(key);
    if (it == data_.end()) return std::nullopt;
    return it->second;
}

bool InMemoryStorageEngine::put(const std::string& key, const std::string& value) {
    std::unique_lock lock(mutex_);
    data_[key] = value;
    return true;
}

bool InMemoryStorageEngine::remove(const std::string& key) {
    std::unique_lock lock(mutex_);
    return data_.erase(key) > 0;
}

void InMemoryStorageEngine::flush() {}

} // namespace kv
