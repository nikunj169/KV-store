#pragma once

#include <string>
#include <cstdint>
#include <functional>

namespace kv {

class TcpServer {
public:
    using ConnectionHandler = std::function<void(int client_fd)>;

    TcpServer(const std::string& host, uint16_t port, ConnectionHandler handler);
    ~TcpServer();

    TcpServer(const TcpServer&) = delete;
    TcpServer& operator=(const TcpServer&) = delete;

    void start();
    void stop();
    int fd() const { return listen_fd_; }

private:
    void set_nonblocking(int fd);
    void set_socket_options(int fd);

    std::string host_;
    uint16_t port_;
    ConnectionHandler handler_;
    int listen_fd_{-1};
    bool running_{false};
};

} // namespace kv
