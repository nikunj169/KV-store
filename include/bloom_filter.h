#pragma once

#include <vector>
#include <cstdint>
#include <string>
#include <functional>

namespace kv {

class BloomFilter {
public:
    explicit BloomFilter(size_t expected_items, double false_positive_rate = 0.01);

    void add(const std::string& key);
    bool possibly_contains(const std::string& key) const;

    std::vector<uint8_t> serialize() const;
    static BloomFilter deserialize(const uint8_t* data, size_t len);

    size_t size_bits() const { return bit_array_.size() * 64; }
    size_t num_hashes() const { return num_hashes_; }

private:
    BloomFilter() = default;
    uint64_t hash(const std::string& key, uint32_t seed) const;

    std::vector<uint64_t> bit_array_;
    size_t num_hashes_{0};
    size_t size_bits_{0};
};

} // namespace kv
