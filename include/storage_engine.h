#pragma once

#include <string>
#include <optional>
#include <vector>
#include <cstdint>
#include <unordered_map>
#include <shared_mutex>

namespace kv {

class IStorageEngine {
public:
    virtual ~IStorageEngine() = default;

    virtual std::optional<std::string> get(const std::string& key) = 0;
    virtual bool put(const std::string& key, const std::string& value) = 0;
    virtual bool remove(const std::string& key) = 0;
    virtual void flush() = 0;
};

class InMemoryStorageEngine : public IStorageEngine {
public:
    std::optional<std::string> get(const std::string& key) override;
    bool put(const std::string& key, const std::string& value) override;
    bool remove(const std::string& key) override;
    void flush() override;

private:
    std::unordered_map<std::string, std::string> data_;
    std::shared_mutex mutex_;
};

} // namespace kv
