#pragma once

#include <string>
#include <cstdint>
#include <vector>
#include <fstream>
#include <mutex>
#include <functional>

namespace kv {

struct WALEntry {
    uint64_t sequence;
    uint32_t key_len;
    uint32_t val_len;
    uint8_t type; // 0=PUT, 1=DELETE
    uint32_t checksum;
    std::string key;
    std::string value;
};

class WALWriter {
public:
    explicit WALWriter(const std::string& filepath);
    ~WALWriter();

    WALWriter(const WALWriter&) = delete;
    WALWriter& operator=(const WALWriter&) = delete;

    uint64_t append_put(const std::string& key, const std::string& value);
    uint64_t append_delete(const std::string& key);
    void sync();
    uint64_t next_sequence() const { return next_seq_; }

    using RecoveryCallback = std::function<void(const WALEntry&)>;
    static void recover(const std::string& filepath, RecoveryCallback callback);

private:
    static uint32_t compute_crc32(const WALEntry& entry);
    void write_entry(const WALEntry& entry);

    std::string filepath_;
    std::ofstream file_;
    std::mutex mutex_;
    uint64_t next_seq_{1};
};

} // namespace kv
