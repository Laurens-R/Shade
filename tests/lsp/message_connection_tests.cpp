//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <cstddef>
#include <format>
#include <limits>
#include <ostream>
#include <sstream>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <integrations/lsp/message_connection.hpp>
#include <shared/limits.hpp>
#include <vendor/nlohmann/json.hpp>

namespace {
    /// Remembers whether the stream was flushed.
    class flushed_buffer : public std::stringbuf {
        public:
            bool is_flushed = false;

            int sync() override {
                is_flushed = true;

                return 0;
            }
    };

    std::string add_header(const std::string_view body) {
        return std::format("Content-Length: {}\r\n\r\n{}", body.length(), body);
    }

    /// The content of all messages until the end of the input, with `invalid` for one that is not JSON.
    std::string read_all(const std::string &text) {
        std::istringstream input(text);
        std::ostringstream output;
        shade::message_connection connection(input, output);
        std::string result;

        while (const auto message = connection.read()) {
            result += message->is_valid ? message->content.dump() : "invalid";
            result += ';';
        }

        return result;
    }

    std::string write(const nlohmann::json &message) {
        std::istringstream input;
        std::ostringstream output;
        shade::message_connection(input, output).write(message);

        return output.str();
    }
}

TEST(message_connection, reads_messages_after_each_other) {
    EXPECT_EQ(read_all(add_header(R"({"id":1})") + add_header(R"({"id":2})")), R"({"id":1};{"id":2};)");
    EXPECT_EQ(read_all(""), "");
}

TEST(message_connection, length_is_in_bytes) {
    EXPECT_EQ(read_all("Content-Length: 6\r\n\r\n\"é€\"" + add_header("1")), "invalid;");
    EXPECT_EQ(read_all("Content-Length: 7\r\n\r\n\"é€\"" + add_header("1")), "\"é€\";1;");
}

TEST(message_connection, new_lines_in_the_content_are_kept) {
    EXPECT_EQ(read_all(add_header("\r\n{\r\n}\n") + add_header("1")), "{};1;");
}

TEST(message_connection, forms_of_the_header) {
    const std::string_view headers[] = {
        "Content-Length: 1\r\n\r\n",
        "content-length: 1\r\n\r\n",
        "CONTENT-LENGTH:1\r\n\r\n",
        "Content-Length: \t1 \r\n\r\n",
        "Content-Length: 1\n\n",
        "Content-Length: 1\r\nContent-Type: application/vscode-jsonrpc; charset=utf-8\r\n\r\n",
        "Content-Type: application/vscode-jsonrpc; charset=utf-8\r\nContent-Length: 1\r\n\r\n",
        "no separator\r\nContent-Length: 1\r\n\r\n"
    };

    for (const auto header : headers) {
        EXPECT_EQ(read_all(std::string(header) + "7" + add_header("8")), "7;8;") << header;
    }
}

TEST(message_connection, header_without_usable_length_ends_the_input) {
    const std::string_view headers[] = {
        "\r\n",
        "Content-Type: text\r\n\r\n",
        "Content-Length:\r\n\r\n",
        "Content-Length: \r\n\r\n",
        "Content-Length: -1\r\n\r\n",
        "Content-Length: 1a\r\n\r\n",
        "Content-Length: a\r\n\r\n",
        "Content-Length: 1 1\r\n\r\n",
        "Content-Length: 1.0\r\n\r\n",
        "Content-Length: 99999999999999999999999\r\n\r\n"
    };

    for (const auto header : headers) {
        EXPECT_EQ(read_all(add_header("7") + std::string(header) + "1" + add_header("8")), "7;") << header;
    }
}

TEST(message_connection, length_above_the_limit_is_not_usable) {
    EXPECT_EQ(read_all(std::format("Content-Length: {}\r\n\r\n1", shade::limits::maximum_message_size + 1)), "");
    EXPECT_EQ(read_all(std::format("Content-Length: {}\r\n\r\n1", std::numeric_limits<size_t>::max())), "");
}

TEST(message_connection, input_that_stops_in_a_message) {
    EXPECT_EQ(read_all(add_header("7") + "Content-Length: 1"), "7;");
    EXPECT_EQ(read_all(add_header("7") + "Content-Length: 1\r\n"), "7;");
    EXPECT_EQ(read_all(add_header("7") + "Content-Length: 1\r\n\r\n"), "7;");
    EXPECT_EQ(read_all(add_header("7") + "Content-Length: 3\r\n\r\n12"), "7;");
}

TEST(message_connection, continues_after_content_that_is_not_json) {
    const std::string_view contents[] = {"", "{", "{} {}", "{'id': 1}", "\"\xFF\"", "1e999"};

    for (const auto content : contents) {
        EXPECT_EQ(read_all(add_header(content) + add_header("8")), "invalid;8;") << content;
    }
}

TEST(message_connection, json_that_is_not_an_object_is_valid) {
    EXPECT_EQ(read_all(add_header("[]") + add_header("null") + add_header("\"a\"")), "[];null;\"a\";");
}

TEST(message_connection, deeply_nested_content) {
    const std::string content(100'000, '[');

    EXPECT_EQ(read_all(add_header(content)), "invalid;");
}

TEST(message_connection, writes_the_header_and_the_version) {
    EXPECT_EQ(write({{"id", 1}}), "Content-Length: 24\r\n\r\n{\"id\":1,\"jsonrpc\":\"2.0\"}");
}

TEST(message_connection, written_message_can_be_read) {
    const nlohmann::json message = {{"id", "é€😀"}, {"jsonrpc", "2.0"}, {"result", nullptr}};

    EXPECT_EQ(read_all(write(message) + write(message)), message.dump() + ";" + message.dump() + ";");
}

TEST(message_connection, invalid_utf_8_is_replaced) {
    EXPECT_EQ(read_all(write({{"id", "a\xFF" "b"}})), "{\"id\":\"a\uFFFDb\",\"jsonrpc\":\"2.0\"};");
}

TEST(message_connection, writes_the_buffer_immediately) {
    std::istringstream input;
    flushed_buffer buffer;
    std::ostream output(&buffer);
    shade::message_connection(input, output).write({{"id", 1}});

    EXPECT_TRUE(buffer.is_flushed);
}

TEST(message_connection, reading_does_not_use_the_output) {
    std::ostringstream output;
    std::istringstream input;
    input.tie(&output);
    const shade::message_connection connection(input, output);

    EXPECT_EQ(input.tie(), nullptr);
}
