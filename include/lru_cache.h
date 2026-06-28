#pragma once

#include <string>
#include <unordered_map>
#include <list>
#include <shared_mutex>
#include <optional>
#include <functional>

namespace kv {

class LRUCache {
public:
    explicit LRUCache(size_t capacity);

    std::optional<std::string> get(const std::string& key);
    void put(const std::string& key, const std::string& value);
    bool remove(const std::string& key);
    size_t size() const;
    void clear();

    using EvictionCallback = std::function<void(const std::string&, const std::string&)>;
    void set_eviction_callback(EvictionCallback cb);

private:
    struct Entry {
        std::string key;
        std::string value;
    };

    using ListIter = std::list<Entry>::iterator;

    void evict();
    void move_to_front(ListIter it);

    size_t capacity_;
    std::list<Entry> order_;
    std::unordered_map<std::string, ListIter> index_;
    mutable std::shared_mutex mutex_;
    EvictionCallback eviction_cb_;
};

} // namespace kv
