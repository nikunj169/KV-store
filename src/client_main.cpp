#include "protocol.h"
#include <iostream>
#include <string>
#include <sys/socket.h>
#include <netinet/in.h>
#include <netinet/tcp.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <cstring>

using namespace kv;

static bool send_all(int fd, const uint8_t* data, size_t len) {
    size_t sent = 0;
    while (sent < len) {
        ssize_t n = send(fd, data + sent, len - sent, 0);
        if (n <= 0) return false;
        sent += n;
    }
    return true;
}

static bool recv_all(int fd, uint8_t* buf, size_t len) {
    size_t total = 0;
    while (total < len) {
        ssize_t n = recv(fd, buf + total, len - total, 0);
        if (n <= 0) return false;
        total += n;
    }
    return true;
}

static std::optional<Response> send_request(int fd, const Request& req) {
    auto buf = serialize_request(req);
    if (!send_all(fd, buf.data(), buf.size())) return std::nullopt;

    uint8_t hdr[RESPONSE_HEADER_SIZE];
    if (!recv_all(fd, hdr, RESPONSE_HEADER_SIZE)) return std::nullopt;

    ResponseHeader rhdr;
    std::memcpy(&rhdr, hdr, RESPONSE_HEADER_SIZE);
    uint32_t val_len = ntohl(rhdr.val_len);

    std::vector<uint8_t> resp_buf(RESPONSE_HEADER_SIZE + val_len);
    std::memcpy(resp_buf.data(), hdr, RESPONSE_HEADER_SIZE);
    if (val_len > 0) {
        if (!recv_all(fd, resp_buf.data() + RESPONSE_HEADER_SIZE, val_len)) return std::nullopt;
    }

    return deserialize_response(resp_buf.data(), resp_buf.size());
}

int main(int argc, char* argv[]) {
    std::string host = "127.0.0.1";
    uint16_t port = 9090;

    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--port" && i + 1 < argc) port = std::stoi(argv[++i]);
        else if (arg == "--host" && i + 1 < argc) host = argv[++i];
    }

    int fd = socket(AF_INET, SOCK_STREAM, 0);
    if (fd < 0) { perror("socket"); return 1; }

    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    inet_pton(AF_INET, host.c_str(), &addr.sin_addr);

    if (connect(fd, reinterpret_cast<sockaddr*>(&addr), sizeof(addr)) < 0) {
        perror("connect");
        return 1;
    }

    int opt = 1;
    setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &opt, sizeof(opt));

    std::cout << "Connected to " << host << ":" << port << std::endl;
    std::cout << "Commands: GET <key>, SET <key> <value>, DEL <key>, PING, QUIT" << std::endl;

    std::string line;
    while (std::cout << "> " && std::getline(std::cin, line)) {
        if (line.empty()) continue;

        // Parse command
        std::string cmd, key, value;
        size_t pos = line.find(' ');
        cmd = line.substr(0, pos);
        if (pos != std::string::npos) {
            size_t pos2 = line.find(' ', pos + 1);
            if (pos2 != std::string::npos) {
                key = line.substr(pos + 1, pos2 - pos - 1);
                value = line.substr(pos2 + 1);
            } else {
                key = line.substr(pos + 1);
            }
        }

        Request req;
        if (cmd == "GET" || cmd == "get") {
            req.opcode = Opcode::GET;
            req.key = key;
        } else if (cmd == "SET" || cmd == "set") {
            req.opcode = Opcode::SET;
            req.key = key;
            req.value = value;
        } else if (cmd == "DEL" || cmd == "del") {
            req.opcode = Opcode::DEL;
            req.key = key;
        } else if (cmd == "PING" || cmd == "ping") {
            req.opcode = Opcode::PING;
        } else if (cmd == "QUIT" || cmd == "quit") {
            break;
        } else {
            std::cout << "Unknown command: " << cmd << std::endl;
            continue;
        }

        auto resp = send_request(fd, req);
        if (!resp) {
            std::cout << "Error: connection lost" << std::endl;
            break;
        }

        switch (resp->status) {
            case StatusCode::OK:
                if (req.opcode == Opcode::GET) {
                    std::cout << resp->value << std::endl;
                } else {
                    std::cout << "OK" << std::endl;
                }
                break;
            case StatusCode::NOT_FOUND:
                std::cout << "NOT FOUND" << std::endl;
                break;
            case StatusCode::ERROR:
                std::cout << "ERROR" << std::endl;
                break;
            case StatusCode::INVALID_REQUEST:
                std::cout << "INVALID REQUEST" << std::endl;
                break;
        }
    }

    close(fd);
    return 0;
}
