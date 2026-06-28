#pragma once

#include "protocol.h"
#include "lru_cache.h"
#include <string>
#include <functional>

namespace kv {

class ConnectionHandler {
public:
    using StorageGetter = std::function<std::optional<std::string>(const std::string&)>;
    using StorageSetter = std::function<bool(const std::string&, const std::string&)>;
    using StorageDeleter = std::function<bool(const std::string&)>;

    ConnectionHandler(LRUCache& cache,
                      StorageGetter storage_get,
                      StorageSetter storage_set,
                      StorageDeleter storage_del);

    void handle(int client_fd);

private:
    bool read_full(int fd, uint8_t* buf, size_t len);
    bool write_full(int fd, const uint8_t* buf, size_t len);

    Response handle_request(const Request& req);

    LRUCache& cache_;
    StorageGetter storage_get_;
    StorageSetter storage_set_;
    StorageDeleter storage_del_;
};

} // namespace kv
