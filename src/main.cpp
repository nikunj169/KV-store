#include "tcp_server.h"
#include "connection_handler.h"
#include "thread_pool.h"
#include "lru_cache.h"
#include "lsm_storage_engine.h"
#include <iostream>
#include <signal.h>
#include <memory>

static std::unique_ptr<kv::TcpServer> g_server;

void signal_handler(int) {
    if (g_server) g_server->stop();
}

int main(int argc, char* argv[]) {
    std::string host = "0.0.0.0";
    uint16_t port = 9090;
    std::string data_dir = "./data";
    size_t cache_capacity = 10000;
    size_t num_threads = std::thread::hardware_concurrency();

    for (int i = 1; i < argc; i++) {
        std::string arg = argv[i];
        if (arg == "--port" && i + 1 < argc) port = std::stoi(argv[++i]);
        else if (arg == "--host" && i + 1 < argc) host = argv[++i];
        else if (arg == "--data" && i + 1 < argc) data_dir = argv[++i];
        else if (arg == "--cache-size" && i + 1 < argc) cache_capacity = std::stoul(argv[++i]);
        else if (arg == "--threads" && i + 1 < argc) num_threads = std::stoul(argv[++i]);
    }

    signal(SIGINT, signal_handler);
    signal(SIGTERM, signal_handler);

    std::cout << "Starting KV server on " << host << ":" << port << std::endl;
    std::cout << "Threads: " << num_threads << ", Cache: " << cache_capacity << std::endl;
    std::cout << "Data dir: " << data_dir << std::endl;

    auto engine = std::make_shared<kv::LSMStorageEngine>(data_dir);
    kv::LRUCache cache(cache_capacity);

    kv::ConnectionHandler handler(
        cache,
        [engine](const std::string& key) -> std::optional<std::string> {
            return engine->get(key);
        },
        [engine](const std::string& key, const std::string& value) -> bool {
            return engine->put(key, value);
        },
        [engine](const std::string& key) -> bool {
            return engine->remove(key);
        }
    );

    kv::ThreadPool pool(num_threads);

    auto conn_handler = [&pool, &handler](int client_fd) {
        pool.submit([&handler, client_fd]() {
            handler.handle(client_fd);
        });
    };

    g_server = std::make_unique<kv::TcpServer>(host, port, conn_handler);
    g_server->start();

    pool.shutdown();
    std::cout << "Server stopped." << std::endl;
    return 0;
}
