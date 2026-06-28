#include "connection_handler.h"
#include <sys/socket.h>
#include <unistd.h>
#include <cstring>

namespace kv {

ConnectionHandler::ConnectionHandler(LRUCache& cache,
                                     StorageGetter storage_get,
                                     StorageSetter storage_set,
                                     StorageDeleter storage_del)
    : cache_(cache),
      storage_get_(std::move(storage_get)),
      storage_set_(std::move(storage_set)),
      storage_del_(std::move(storage_del)) {}

bool ConnectionHandler::read_full(int fd, uint8_t* buf, size_t len) {
    size_t total = 0;
    while (total < len) {
        ssize_t n = recv(fd, buf + total, len - total, 0);
        if (n <= 0) return false;
        total += n;
    }
    return true;
}

bool ConnectionHandler::write_full(int fd, const uint8_t* buf, size_t len) {
    size_t total = 0;
    while (total < len) {
        ssize_t n = send(fd, buf + total, len - total, MSG_NOSIGNAL);
        if (n <= 0) return false;
        total += n;
    }
    return true;
}

void ConnectionHandler::handle(int client_fd) {
    uint8_t hdr_buf[REQUEST_HEADER_SIZE];

    while (true) {
        if (!read_full(client_fd, hdr_buf, REQUEST_HEADER_SIZE)) {
            close(client_fd);
            return;
        }

        RequestHeader hdr;
        std::memcpy(&hdr, hdr_buf, REQUEST_HEADER_SIZE);

        uint16_t key_len = ntohs(hdr.key_len);
        uint32_t val_len = ntohl(hdr.val_len);
        size_t payload_len = key_len + val_len;

        std::vector<uint8_t> payload(payload_len);
        if (payload_len > 0) {
            if (!read_full(client_fd, payload.data(), payload_len)) {
                close(client_fd);
                return;
            }
        }

        std::vector<uint8_t> full_msg(REQUEST_HEADER_SIZE + payload_len);
        std::memcpy(full_msg.data(), hdr_buf, REQUEST_HEADER_SIZE);
        if (payload_len > 0) {
            std::memcpy(full_msg.data() + REQUEST_HEADER_SIZE, payload.data(), payload_len);
        }

        auto req = deserialize_request(full_msg.data(), full_msg.size());
        if (!req) {
            auto err = make_error_response(StatusCode::INVALID_REQUEST);
            write_full(client_fd, err.data(), err.size());
            continue;
        }

        Response resp = handle_request(*req);
        auto resp_buf = serialize_response(resp);
        if (!write_full(client_fd, resp_buf.data(), resp_buf.size())) {
            close(client_fd);
            return;
        }
    }
}

Response ConnectionHandler::handle_request(const Request& req) {
    Response resp;

    switch (req.opcode) {
        case Opcode::GET: {
            auto cached = cache_.get(req.key);
            if (cached) {
                resp.status = StatusCode::OK;
                resp.value = *cached;
                return resp;
            }

            auto val = storage_get_(req.key);
            if (val) {
                cache_.put(req.key, *val);
                resp.status = StatusCode::OK;
                resp.value = *val;
            } else {
                resp.status = StatusCode::NOT_FOUND;
            }
            return resp;
        }

        case Opcode::SET: {
            bool ok = storage_set_(req.key, req.value);
            if (ok) {
                cache_.put(req.key, req.value);
                resp.status = StatusCode::OK;
            } else {
                resp.status = StatusCode::ERROR;
            }
            return resp;
        }

        case Opcode::DEL: {
            bool ok = storage_del_(req.key);
            if (ok) {
                cache_.remove(req.key);
                resp.status = StatusCode::OK;
            } else {
                resp.status = StatusCode::NOT_FOUND;
            }
            return resp;
        }

        case Opcode::PING: {
            resp.status = StatusCode::OK;
            return resp;
        }

        default: {
            resp.status = StatusCode::INVALID_REQUEST;
            return resp;
        }
    }
}

} // namespace kv
