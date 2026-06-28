cmake_minimum_required(VERSION 3.16)
project(kv_store VERSION 1.0.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(BUILD_TESTS "Build unit tests" ON)

add_library(kv_core
    src/protocol.cpp
    src/lru_cache.cpp
    src/thread_pool.cpp
    src/tcp_server.cpp
    src/connection_handler.cpp
    src/wal.cpp
    src/memtable.cpp
    src/bloom_filter.cpp
    src/sstable.cpp
    src/compaction.cpp
    src/storage_engine.cpp
    src/lsm_storage_engine.cpp
)

target_include_directories(kv_core PUBLIC include)

find_package(ZLIB REQUIRED)
target_link_libraries(kv_core PUBLIC ZLIB::ZLIB)

add_executable(kv_server src/main.cpp)
target_link_libraries(kv_server PRIVATE kv_core)
target_link_libraries(kv_server PRIVATE pthread)

add_executable(kv_client src/client_main.cpp)
target_link_libraries(kv_client PRIVATE kv_core)

if(BUILD_TESTS)
    enable_testing()
    find_package(GTest QUIET)
    if(GTest_FOUND)
        add_executable(kv_tests
            tests/test_lru_cache.cpp
            tests/test_protocol.cpp
            tests/test_memtable.cpp
            tests/test_bloom_filter.cpp
            tests/test_wal.cpp
            tests/test_sstable.cpp
            tests/test_thread_pool.cpp
        )
        target_link_libraries(kv_tests PRIVATE kv_core GTest::gtest GTest::gtest_main pthread)
        add_test(NAME kv_tests COMMAND kv_tests)
    else()
        message(STATUS "Google Test not found. Tests will not be built. Install with: brew install googletest")
    endif()
endif()
