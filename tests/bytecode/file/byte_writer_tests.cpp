//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/file/byte_writer.hpp>
#include <shared/bytecode/opcode.hpp>

#include "file_bytes.hpp"

using shade::byte_writer;

namespace {
    template <typename type>
    std::vector<std::byte> write(const type &value) {
        byte_writer writer;
        writer.exchange(value);

        return writer.take_bytes();
    }

    /// For a list or a value that can be absent.
    template <typename type>
    std::vector<std::byte> write_with_values(const type &value) {
        byte_writer writer;
        writer.exchange(value, [&writer](const auto &inner_value) { writer.exchange(inner_value); });

        return writer.take_bytes();
    }

    template <typename type>
    std::vector<std::byte> write_optional_number(const type number) {
        byte_writer writer;
        writer.exchange_optional_number(number);

        return writer.take_bytes();
    }
}

TEST(byte_writer, unsigned_integer) {
    EXPECT_EQ(write(uint64_t{0}), create_bytes({0}));
    EXPECT_EQ(write(uint8_t{127}), create_bytes({0x7F}));
    EXPECT_EQ(write(uint8_t{128}), create_bytes({0x80, 0x01}));
    EXPECT_EQ(write(uint16_t{300}), create_bytes({0xAC, 0x02}));
    EXPECT_EQ(write(std::numeric_limits<uint32_t>::max()), create_bytes({0xFF, 0xFF, 0xFF, 0xFF, 0x0F}));
    EXPECT_EQ(write(std::numeric_limits<uint64_t>::max()), create_bytes({0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x01}));
}

TEST(byte_writer, signed_integer) {
    EXPECT_EQ(write(int64_t{5}), create_bytes({5}));
    EXPECT_EQ(write(int64_t{-1}), create_bytes({0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x01}));
    EXPECT_EQ(write(std::numeric_limits<int64_t>::min()), create_bytes({0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x01}));
}

TEST(byte_writer, bool_and_enum) {
    EXPECT_EQ(write(false), create_bytes({0}));
    EXPECT_EQ(write(true), create_bytes({1}));
    EXPECT_EQ(write(shade::opcode::constant), create_bytes({0}));
    EXPECT_EQ(write(shade::bytecode_type::address), create_bytes({7}));
}

TEST(byte_writer, text) {
    EXPECT_EQ(write(std::string()), create_bytes({0}));
    EXPECT_EQ(write(std::string("a\0b", 3)), create_bytes({3, 'a', 0, 'b'}));
}

TEST(byte_writer, list) {
    EXPECT_EQ(write_with_values(std::vector<uint32_t>()), create_bytes({0}));
    EXPECT_EQ(write_with_values(std::vector<uint32_t>{1, 128}), create_bytes({2, 1, 0x80, 0x01}));
}

TEST(byte_writer, value_that_can_be_absent) {
    EXPECT_EQ(write_with_values(std::optional<uint32_t>()), create_bytes({0}));
    EXPECT_EQ(write_with_values(std::optional<uint32_t>(0)), create_bytes({1, 0}));
}

TEST(byte_writer, register_and_position) {
    EXPECT_EQ(write(shade::register_number{0}), create_bytes({0}));
    EXPECT_EQ(write_optional_number(shade::register_number{0}), create_bytes({1}));
    EXPECT_EQ(write_optional_number(shade::register_number{127}), create_bytes({0x80, 0x01}));
    EXPECT_EQ(write_optional_number(shade::no_register), create_bytes({0}));
    EXPECT_EQ(write_optional_number(shade::no_position), create_bytes({0}));
}

TEST(byte_writer, number_of_a_fixed_size) {
    byte_writer writer;
    writer.write_fixed(uint16_t{0x0102});
    writer.write_fixed(uint32_t{0x03040506});
    writer.write_fixed(uint64_t{0x0708090A0B0C0D0E});

    EXPECT_EQ(writer.get_bytes(), create_bytes({0x02, 0x01, 0x06, 0x05, 0x04, 0x03, 0x0E, 0x0D, 0x0C, 0x0B, 0x0A, 0x09, 0x08, 0x07}));
}
