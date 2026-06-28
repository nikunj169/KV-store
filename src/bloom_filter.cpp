#include "bloom_filter.h"
#include <cmath>
#include <cstring>

namespace kv {

static uint64_t murmurhash3_64(const void* key, size_t len, uint32_t seed) {
    const uint8_t* data = reinterpret_cast<const uint8_t*>(key);
    uint64_t h = seed;

    const size_t nblocks = len / 8;
    for (size_t i = 0; i < nblocks; i++) {
        uint64_t k;
        std::memcpy(&k, data + i * 8, 8);
        k *= 0xff51afd7ed558ccdULL;
        k = (k << 31) | (k >> 33);
        k *= 0xc4ceb9fe1a85ec53ULL;
        h ^= k;
        h = (h << 27) | (h >> 37);
        h = h * 5 + 0x52dce729;
    }

    const uint8_t* tail = data + nblocks * 8;
    uint64_t k = 0;
    switch (len & 7) {
        case 7: k ^= uint64_t(tail[6]) << 48; [[fallthrough]];
        case 6: k ^= uint64_t(tail[5]) << 40; [[fallthrough]];
        case 5: k ^= uint64_t(tail[4]) << 32; [[fallthrough]];
        case 4: k ^= uint64_t(tail[3]) << 24; [[fallthrough]];
        case 3: k ^= uint64_t(tail[2]) << 16; [[fallthrough]];
        case 2: k ^= uint64_t(tail[1]) << 8; [[fallthrough]];
        case 1: k ^= uint64_t(tail[0]);
                k *= 0xff51afd7ed558ccdULL;
                k = (k << 31) | (k >> 33);
                k *= 0xc4ceb9fe1a85ec53ULL;
                h ^= k;
    }

    h ^= len;
    h ^= h >> 33;
    h *= 0xff51afd7ed558ccdULL;
    h ^= h >> 33;
    h *= 0xc4ceb9fe1a85ec53ULL;
    h ^= h >> 33;
    return h;
}

BloomFilter::BloomFilter(size_t expected_items, double false_positive_rate) {
    size_bits_ = static_cast<size_t>(
        -static_cast<double>(expected_items) * std::log(false_positive_rate) / (std::log(2) * std::log(2)));
    if (size_bits_ < 64) size_bits_ = 64;
    num_hashes_ = static_cast<size_t>(
        static_cast<double>(size_bits_) / expected_items * std::log(2));
    if (num_hashes_ < 1) num_hashes_ = 1;
    if (num_hashes_ > 30) num_hashes_ = 30;

    bit_array_.resize((size_bits_ + 63) / 64, 0);
    size_bits_ = bit_array_.size() * 64;
}

uint64_t BloomFilter::hash(const std::string& key, uint32_t seed) const {
    return murmurhash3_64(key.data(), key.size(), seed);
}

void BloomFilter::add(const std::string& key) {
    for (size_t i = 0; i < num_hashes_; i++) {
        uint64_t h = hash(key, static_cast<uint32_t>(i));
        size_t bit = h % size_bits_;
        bit_array_[bit / 64] |= (1ULL << (bit % 64));
    }
}

bool BloomFilter::possibly_contains(const std::string& key) const {
    for (size_t i = 0; i < num_hashes_; i++) {
        uint64_t h = hash(key, static_cast<uint32_t>(i));
        size_t bit = h % size_bits_;
        if (!(bit_array_[bit / 64] & (1ULL << (bit % 64)))) {
            return false;
        }
    }
    return true;
}

std::vector<uint8_t> BloomFilter::serialize() const {
    size_t total = sizeof(uint64_t) * 2 + bit_array_.size() * sizeof(uint64_t);
    std::vector<uint8_t> buf(total);
    size_t offset = 0;

    std::memcpy(buf.data() + offset, &size_bits_, sizeof(uint64_t));
    offset += sizeof(uint64_t);
    std::memcpy(buf.data() + offset, &num_hashes_, sizeof(uint64_t));
    offset += sizeof(uint64_t);
    std::memcpy(buf.data() + offset, bit_array_.data(), bit_array_.size() * sizeof(uint64_t));

    return buf;
}

BloomFilter BloomFilter::deserialize(const uint8_t* data, size_t len) {
    if (len < 16) throw std::runtime_error("Invalid bloom filter data");

    uint64_t size_bits, num_hashes;
    std::memcpy(&size_bits, data, sizeof(uint64_t));
    std::memcpy(&num_hashes, data + 8, sizeof(uint64_t));

    size_t arr_size = (size_bits + 63) / 64;
    std::vector<uint64_t> bits(arr_size, 0);
    if (len >= 16 + arr_size * sizeof(uint64_t)) {
        std::memcpy(bits.data(), data + 16, arr_size * sizeof(uint64_t));
    }

    BloomFilter bf;
    bf.size_bits_ = size_bits;
    bf.num_hashes_ = num_hashes;
    bf.bit_array_ = std::move(bits);
    return bf;
}

} // namespace kv
