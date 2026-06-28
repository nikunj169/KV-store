#include "lru_cache.h"

namespace kv {

LRUCache::LRUCache(size_t capacity) : capacity_(capacity) {}

std::optional<std::string> LRUCache::get(const std::string& key) {
    std::shared_lock lock(mutex_);
    auto it = index_.find(key);
    if (it == index_.end()) return std::nullopt;

    auto list_it = it->second;
    std::string val = list_it->value;
    lock.unlock();

    std::unique_lock wlock(mutex_);
    it = index_.find(key);
    if (it != index_.end()) {
        move_to_front(it->second);
    }
    return val;
}

void LRUCache::put(const std::string& key, const std::string& value) {
    std::unique_lock lock(mutex_);
    auto it = index_.find(key);
    if (it != index_.end()) {
        auto list_it = it->second;
        list_it->value = value;
        move_to_front(list_it);
        return;
    }

    while (index_.size() >= capacity_) {
        evict();
    }

    order_.push_front({key, value});
    index_[key] = order_.begin();
}

bool LRUCache::remove(const std::string& key) {
    std::unique_lock lock(mutex_);
    auto it = index_.find(key);
    if (it == index_.end()) return false;

    order_.erase(it->second);
    index_.erase(it);
    return true;
}

size_t LRUCache::size() const {
    std::shared_lock lock(mutex_);
    return index_.size();
}

void LRUCache::clear() {
    std::unique_lock lock(mutex_);
    order_.clear();
    index_.clear();
}

void LRUCache::set_eviction_callback(EvictionCallback cb) {
    std::unique_lock lock(mutex_);
    eviction_cb_ = std::move(cb);
}

void LRUCache::evict() {
    if (order_.empty()) return;

    auto& victim = order_.back();
    if (eviction_cb_) {
        eviction_cb_(victim.key, victim.value);
    }
    index_.erase(victim.key);
    order_.pop_back();
}

void LRUCache::move_to_front(ListIter it) {
    order_.splice(order_.begin(), order_, it);
}

} // namespace kv
