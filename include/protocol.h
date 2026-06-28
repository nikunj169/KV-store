#pragma once

#include <cstdint>
#include <cstring>
#include <string>
#include <vector>
#include <optional>
#include <stdexcept>

namespace kv {

enum class Opcode : uint8_t {
    GET = 1,
    SET = 2,
    DEL = 3,
    PING = 4,
};

enum class StatusCode : uint8_t {
    OK = 0,
    NOT_FOUND = 1,
    ERROR = 2,
    INVALID_REQUEST = 3,
};

constexpr uint16_t MAGIC = 0xDEAD;
constexpr uint8_t PROTOCOL_VERSION = 1;

#pragma pack(push, 1)
struct RequestHeader {
    uint16_t magic;
    uint8_t version;
    uint8_t opcode;
    uint16_t key_len;
    uint32_t val_len;
};

struct ResponseHeader {
    uint16_t magic;
    uint8_t version;
    uint8_t status;
    uint32_t val_len;
};
#pragma pack(pop)

constexpr size_t REQUEST_HEADER_SIZE = sizeof(RequestHeader);
constexpr size_t RESPONSE_HEADER_SIZE = sizeof(ResponseHeader);

struct Request {
    Opcode opcode;
    std::string key;
    std::string value;
};

struct Response {
    StatusCode status;
    std::string value;
};

class ProtocolError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

std::vector<uint8_t> serialize_request(const Request& req);
std::vector<uint8_t> serialize_response(const Response& resp);

std::optional<Request> deserialize_request(const uint8_t* data, size_t len);
std::optional<Response> deserialize_response(const uint8_t* data, size_t len);

std::vector<uint8_t> make_error_response(StatusCode status);

} // namespace kv
