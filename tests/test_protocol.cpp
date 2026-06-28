#include <gtest/gtest.h>
#include "protocol.h"

using namespace kv;

TEST(ProtocolTest, SerializeDeserializeRequest) {
    Request req;
    req.opcode = Opcode::SET;
    req.key = "mykey";
    req.value = "myvalue";

    auto buf = serialize_request(req);
    auto result = deserialize_request(buf.data(), buf.size());

    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->opcode, Opcode::SET);
    EXPECT_EQ(result->key, "mykey");
    EXPECT_EQ(result->value, "myvalue");
}

TEST(ProtocolTest, SerializeDeserializeGetRequest) {
    Request req;
    req.opcode = Opcode::GET;
    req.key = "test_key";

    auto buf = serialize_request(req);
    auto result = deserialize_request(buf.data(), buf.size());

    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->opcode, Opcode::GET);
    EXPECT_EQ(result->key, "test_key");
    EXPECT_TRUE(result->value.empty());
}

TEST(ProtocolTest, SerializeDeserializeResponse) {
    Response resp;
    resp.status = StatusCode::OK;
    resp.value = "hello";

    auto buf = serialize_response(resp);
    auto result = deserialize_response(buf.data(), buf.size());

    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->status, StatusCode::OK);
    EXPECT_EQ(result->value, "hello");
}

TEST(ProtocolTest, ErrorResponse) {
    auto buf = make_error_response(StatusCode::NOT_FOUND);
    auto result = deserialize_response(buf.data(), buf.size());

    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->status, StatusCode::NOT_FOUND);
}

TEST(ProtocolTest, InvalidMagic) {
    std::vector<uint8_t> buf(REQUEST_HEADER_SIZE, 0);
    auto result = deserialize_request(buf.data(), buf.size());
    EXPECT_FALSE(result.has_value());
}

TEST(ProtocolTest, TruncatedData) {
    std::vector<uint8_t> buf(3, 0xFF);
    auto result = deserialize_request(buf.data(), buf.size());
    EXPECT_FALSE(result.has_value());
}

TEST(ProtocolTest, PingRequest) {
    Request req;
    req.opcode = Opcode::PING;

    auto buf = serialize_request(req);
    auto result = deserialize_request(buf.data(), buf.size());

    ASSERT_TRUE(result.has_value());
    EXPECT_EQ(result->opcode, Opcode::PING);
    EXPECT_TRUE(result->key.empty());
}
