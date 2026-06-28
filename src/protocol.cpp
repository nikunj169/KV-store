#include "protocol.h"
#include <arpa/inet.h>

namespace kv {

std::vector<uint8_t> serialize_request(const Request& req) {
    RequestHeader hdr{};
    hdr.magic = htons(MAGIC);
    hdr.version = PROTOCOL_VERSION;
    hdr.opcode = static_cast<uint8_t>(req.opcode);
    hdr.key_len = htons(static_cast<uint16_t>(req.key.size()));
    hdr.val_len = htonl(static_cast<uint32_t>(req.value.size()));

    std::vector<uint8_t> buf(REQUEST_HEADER_SIZE + req.key.size() + req.value.size());
    std::memcpy(buf.data(), &hdr, REQUEST_HEADER_SIZE);
    std::memcpy(buf.data() + REQUEST_HEADER_SIZE, req.key.data(), req.key.size());
    if (!req.value.empty()) {
        std::memcpy(buf.data() + REQUEST_HEADER_SIZE + req.key.size(),
                    req.value.data(), req.value.size());
    }
    return buf;
}

std::vector<uint8_t> serialize_response(const Response& resp) {
    ResponseHeader hdr{};
    hdr.magic = htons(MAGIC);
    hdr.version = PROTOCOL_VERSION;
    hdr.status = static_cast<uint8_t>(resp.status);
    hdr.val_len = htonl(static_cast<uint32_t>(resp.value.size()));

    std::vector<uint8_t> buf(RESPONSE_HEADER_SIZE + resp.value.size());
    std::memcpy(buf.data(), &hdr, RESPONSE_HEADER_SIZE);
    if (!resp.value.empty()) {
        std::memcpy(buf.data() + RESPONSE_HEADER_SIZE, resp.value.data(), resp.value.size());
    }
    return buf;
}

std::optional<Request> deserialize_request(const uint8_t* data, size_t len) {
    if (len < REQUEST_HEADER_SIZE) return std::nullopt;

    RequestHeader hdr;
    std::memcpy(&hdr, data, REQUEST_HEADER_SIZE);

    if (ntohs(hdr.magic) != MAGIC) return std::nullopt;
    if (hdr.version != PROTOCOL_VERSION) return std::nullopt;

    uint16_t key_len = ntohs(hdr.key_len);
    uint32_t val_len = ntohl(hdr.val_len);

    size_t expected = REQUEST_HEADER_SIZE + key_len + val_len;
    if (len < expected) return std::nullopt;

    Request req;
    req.opcode = static_cast<Opcode>(hdr.opcode);
    req.key.assign(reinterpret_cast<const char*>(data + REQUEST_HEADER_SIZE), key_len);
    if (val_len > 0) {
        req.value.assign(reinterpret_cast<const char*>(data + REQUEST_HEADER_SIZE + key_len), val_len);
    }
    return req;
}

std::optional<Response> deserialize_response(const uint8_t* data, size_t len) {
    if (len < RESPONSE_HEADER_SIZE) return std::nullopt;

    ResponseHeader hdr;
    std::memcpy(&hdr, data, RESPONSE_HEADER_SIZE);

    if (ntohs(hdr.magic) != MAGIC) return std::nullopt;
    if (hdr.version != PROTOCOL_VERSION) return std::nullopt;

    uint32_t val_len = ntohl(hdr.val_len);
    size_t expected = RESPONSE_HEADER_SIZE + val_len;
    if (len < expected) return std::nullopt;

    Response resp;
    resp.status = static_cast<StatusCode>(hdr.status);
    if (val_len > 0) {
        resp.value.assign(reinterpret_cast<const char*>(data + RESPONSE_HEADER_SIZE), val_len);
    }
    return resp;
}

std::vector<uint8_t> make_error_response(StatusCode status) {
    Response resp;
    resp.status = status;
    return serialize_response(resp);
}

} // namespace kv
