#include "sstable.h"
#include <algorithm>
#include <cstring>
#include <filesystem>

namespace kv {

// --- SSTableBuilder ---

SSTableBuilder::SSTableBuilder(const std::string& filepath, size_t bloom_expected_items)
    : filepath_(filepath), bloom_filter_(bloom_expected_items) {}

void SSTableBuilder::add(const std::string& key, const std::string& value,
                         uint64_t sequence, bool deleted) {
    entries_.push_back({key, value, sequence, deleted});
    if (!deleted) {
        bloom_filter_.add(key);
    }
}

void SSTableBuilder::finish() {
    // Sort by key
    std::sort(entries_.begin(), entries_.end(),
              [](const SSTableEntry& a, const SSTableEntry& b) { return a.key < b.key; });

    std::ofstream file(filepath_, std::ios::binary);
    if (!file.is_open()) throw std::runtime_error("Cannot create SSTable: " + filepath_);

    // Write data blocks
    uint64_t data_offset = 0;
    std::vector<IndexEntry> index;

    for (const auto& entry : entries_) {
        uint32_t key_len = static_cast<uint32_t>(entry.key.size());
        uint32_t val_len = static_cast<uint32_t>(entry.value.size());
        uint8_t del_flag = entry.deleted ? 1 : 0;

        if (index.empty() || index.back().first_key != entry.key) {
            IndexEntry ie;
            ie.first_key = entry.key;
            ie.offset = data_offset;
            ie.size = 0;
            index.push_back(ie);
        }

        size_t entry_size = sizeof(uint32_t) * 2 + sizeof(uint64_t) + sizeof(uint8_t) +
                           entry.key.size() + entry.value.size();

        file.write(reinterpret_cast<const char*>(&key_len), sizeof(uint32_t));
        file.write(reinterpret_cast<const char*>(&val_len), sizeof(uint32_t));
        file.write(reinterpret_cast<const char*>(&entry.sequence), sizeof(uint64_t));
        file.write(reinterpret_cast<const char*>(&del_flag), sizeof(uint8_t));
        file.write(entry.key.data(), key_len);
        file.write(entry.value.data(), val_len);

        index.back().size += entry_size;
        data_offset += entry_size;
    }

    // Write index block
    uint64_t index_offset = data_offset;
    uint32_t index_count = static_cast<uint32_t>(index.size());
    file.write(reinterpret_cast<const char*>(&index_count), sizeof(uint32_t));
    for (const auto& ie : index) {
        uint16_t fk_len = static_cast<uint16_t>(ie.first_key.size());
        file.write(reinterpret_cast<const char*>(&fk_len), sizeof(uint16_t));
        file.write(ie.first_key.data(), fk_len);
        file.write(reinterpret_cast<const char*>(&ie.offset), sizeof(uint64_t));
        file.write(reinterpret_cast<const char*>(&ie.size), sizeof(uint64_t));
    }

    // Write bloom filter block
    uint64_t bloom_offset = static_cast<uint64_t>(file.tellp());
    auto bloom_data = bloom_filter_.serialize();
    uint32_t bloom_size = static_cast<uint32_t>(bloom_data.size());
    file.write(reinterpret_cast<const char*>(&bloom_size), sizeof(uint32_t));
    file.write(reinterpret_cast<const char*>(bloom_data.data()), bloom_size);

    // Write footer
    uint64_t max_seq = 0;
    for (const auto& e : entries_) {
        if (e.sequence > max_seq) max_seq = e.sequence;
    }

    file.write(reinterpret_cast<const char*>(&index_offset), sizeof(uint64_t));
    file.write(reinterpret_cast<const char*>(&bloom_offset), sizeof(uint64_t));
    file.write(reinterpret_cast<const char*>(&max_seq), sizeof(uint64_t));

    // Magic footer
    uint32_t magic = 0x53535442; // "SSTB"
    file.write(reinterpret_cast<const char*>(&magic), sizeof(uint32_t));

    file.flush();
    file.close();
}

// --- SSTableReader ---

SSTableReader::SSTableReader(const std::string& filepath) : filepath_(filepath) {
    file_.open(filepath, std::ios::binary);
    if (!file_.is_open()) throw std::runtime_error("Cannot open SSTable: " + filepath);

    // Read footer
    file_.seekg(-sizeof(uint64_t) * 3 - sizeof(uint32_t), std::ios::end);
    file_.read(reinterpret_cast<char*>(&index_offset_), sizeof(uint64_t));
    file_.read(reinterpret_cast<char*>(&bloom_offset_), sizeof(uint64_t));
    file_.read(reinterpret_cast<char*>(&max_sequence_), sizeof(uint64_t));

    load_index();
    load_bloom_filter();
}

SSTableReader::~SSTableReader() {
    if (file_.is_open()) file_.close();
}

void SSTableReader::load_index() {
    file_.seekg(index_offset_);

    uint32_t index_count;
    file_.read(reinterpret_cast<char*>(&index_count), sizeof(uint32_t));

    index_.resize(index_count);
    for (uint32_t i = 0; i < index_count; i++) {
        uint16_t fk_len;
        file_.read(reinterpret_cast<char*>(&fk_len), sizeof(uint16_t));
        index_[i].first_key.resize(fk_len);
        file_.read(index_[i].first_key.data(), fk_len);
        file_.read(reinterpret_cast<char*>(&index_[i].offset), sizeof(uint64_t));
        file_.read(reinterpret_cast<char*>(&index_[i].size), sizeof(uint64_t));
    }
}

void SSTableReader::load_bloom_filter() {
    file_.seekg(bloom_offset_);
    uint32_t bloom_size;
    file_.read(reinterpret_cast<char*>(&bloom_size), sizeof(uint32_t));

    std::vector<uint8_t> bloom_data(bloom_size);
    file_.read(reinterpret_cast<char*>(bloom_data.data()), bloom_size);

    bloom_filter_ = std::make_unique<BloomFilter>(BloomFilter::deserialize(bloom_data.data(), bloom_size));
}

std::optional<std::string> SSTableReader::get(const std::string& key) {
    if (bloom_filter_ && !bloom_filter_->possibly_contains(key)) {
        return std::nullopt;
    }

    // Binary search index
    auto it = std::upper_bound(index_.begin(), index_.end(), key,
        [](const std::string& k, const IndexEntry& e) { return k < e.first_key; });

    if (it == index_.begin()) return std::nullopt;
    --it;

    // Scan data block — find latest entry for key
    file_.seekg(it->offset);
    uint64_t remaining = it->size;
    std::optional<std::string> result;
    uint64_t best_seq = 0;
    bool found = false;

    while (remaining > 0) {
        uint32_t k_len, v_len;
        uint64_t seq;
        uint8_t del_flag;

        file_.read(reinterpret_cast<char*>(&k_len), sizeof(uint32_t));
        file_.read(reinterpret_cast<char*>(&v_len), sizeof(uint32_t));
        file_.read(reinterpret_cast<char*>(&seq), sizeof(uint64_t));
        file_.read(reinterpret_cast<char*>(&del_flag), sizeof(uint8_t));

        std::string k(k_len, '\0');
        std::string v(v_len, '\0');
        file_.read(k.data(), k_len);
        file_.read(v.data(), v_len);

        size_t entry_size = sizeof(uint32_t) * 2 + sizeof(uint64_t) + sizeof(uint8_t) + k_len + v_len;
        remaining -= entry_size;

        if (k == key) {
            found = true;
            if (seq >= best_seq) {
                best_seq = seq;
                result = del_flag ? std::nullopt : std::optional<std::string>(v);
            }
        }
        if (k > key && found) break;
    }

    return result;
}

} // namespace kv
