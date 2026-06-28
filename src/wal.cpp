#include "wal.h"
#include <fstream>
#include <cstring>
#include <filesystem>
#include <zlib.h>

namespace kv {

static uint32_t compute_crc(const void* data, size_t len) {
    return crc32(crc32(0L, Z_NULL, 0), reinterpret_cast<const Bytef*>(data), len);
}

WALWriter::WALWriter(const std::string& filepath) : filepath_(filepath) {
    file_.open(filepath, std::ios::binary | std::ios::app);
    if (!file_.is_open()) {
        throw std::runtime_error("Failed to open WAL file: " + filepath);
    }

    // Recover next sequence from existing WAL
    recover(filepath, [this](const WALEntry& entry) {
        if (entry.sequence >= next_seq_) {
            next_seq_ = entry.sequence + 1;
        }
    });
}

WALWriter::~WALWriter() {
    if (file_.is_open()) {
        file_.flush();
        file_.close();
    }
}

uint32_t WALWriter::compute_crc32(const WALEntry& entry) {
    // CRC over key + value + type + sequence
    size_t buf_size = entry.key.size() + entry.value.size() + sizeof(uint64_t) + sizeof(uint8_t);
    std::vector<uint8_t> buf(buf_size);
    size_t offset = 0;

    std::memcpy(buf.data() + offset, &entry.sequence, sizeof(uint64_t));
    offset += sizeof(uint64_t);
    buf[offset] = entry.type;
    offset += sizeof(uint8_t);
    std::memcpy(buf.data() + offset, entry.key.data(), entry.key.size());
    offset += entry.key.size();
    std::memcpy(buf.data() + offset, entry.value.data(), entry.value.size());

    return compute_crc(buf.data(), buf_size);
}

void WALWriter::write_entry(const WALEntry& entry) {
    // Write: seq(8) + key_len(4) + val_len(4) + type(1) + crc(4) + key + value
    uint32_t key_len = static_cast<uint32_t>(entry.key.size());
    uint32_t val_len = static_cast<uint32_t>(entry.value.size());

    file_.write(reinterpret_cast<const char*>(&entry.sequence), sizeof(uint64_t));
    file_.write(reinterpret_cast<const char*>(&key_len), sizeof(uint32_t));
    file_.write(reinterpret_cast<const char*>(&val_len), sizeof(uint32_t));
    file_.write(reinterpret_cast<const char*>(&entry.type), sizeof(uint8_t));
    file_.write(reinterpret_cast<const char*>(&entry.checksum), sizeof(uint32_t));
    file_.write(entry.key.data(), key_len);
    file_.write(entry.value.data(), val_len);
}

uint64_t WALWriter::append_put(const std::string& key, const std::string& value) {
    std::lock_guard lock(mutex_);

    WALEntry entry;
    entry.sequence = next_seq_++;
    entry.key_len = static_cast<uint32_t>(key.size());
    entry.val_len = static_cast<uint32_t>(value.size());
    entry.type = 0; // PUT
    entry.key = key;
    entry.value = value;
    entry.checksum = compute_crc32(entry);

    write_entry(entry);
    file_.flush();
    return entry.sequence;
}

uint64_t WALWriter::append_delete(const std::string& key) {
    std::lock_guard lock(mutex_);

    WALEntry entry;
    entry.sequence = next_seq_++;
    entry.key_len = static_cast<uint32_t>(key.size());
    entry.val_len = 0;
    entry.type = 1; // DELETE
    entry.key = key;
    entry.checksum = compute_crc32(entry);

    write_entry(entry);
    file_.flush();
    return entry.sequence;
}

void WALWriter::sync() {
    std::lock_guard lock(mutex_);
    file_.flush();
}

void WALWriter::recover(const std::string& filepath, RecoveryCallback callback) {
    std::ifstream file(filepath, std::ios::binary);
    if (!file.is_open()) return;

    while (file.good()) {
        uint64_t seq;
        uint32_t key_len, val_len;
        uint8_t type;
        uint32_t checksum;

        file.read(reinterpret_cast<char*>(&seq), sizeof(uint64_t));
        if (file.eof()) break;
        file.read(reinterpret_cast<char*>(&key_len), sizeof(uint32_t));
        file.read(reinterpret_cast<char*>(&val_len), sizeof(uint32_t));
        file.read(reinterpret_cast<char*>(&type), sizeof(uint8_t));
        file.read(reinterpret_cast<char*>(&checksum), sizeof(uint32_t));

        if (key_len > 1024 * 1024 || val_len > 10 * 1024 * 1024) break;

        std::string key(key_len, '\0');
        std::string value(val_len, '\0');
        file.read(key.data(), key_len);
        file.read(value.data(), val_len);

        if (!file.good()) break;

        WALEntry entry;
        entry.sequence = seq;
        entry.key_len = key_len;
        entry.val_len = val_len;
        entry.type = type;
        entry.checksum = checksum;
        entry.key = std::move(key);
        entry.value = std::move(value);

        // Verify CRC
        if (compute_crc32(entry) != checksum) break;

        callback(entry);
    }
}

} // namespace kv
