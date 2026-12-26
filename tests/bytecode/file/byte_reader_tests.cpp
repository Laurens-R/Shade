//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <limits>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/c_type.hpp>
#include <shared/bytecode/external_function.hpp>
#include <shared/bytecode/file/byte_reader.hpp>
#include <shared/bytecode/file/byte_writer.hpp>
#include <shared/bytecode/opcode.hpp>
#include <shared/platform.hpp>

#include "file_bytes.hpp"

using shade::byte_reader;
using shade::byte_writer;

namespace {
    /// The value in the bytes. Empty if the reader finds a mistake, or if bytes are left.
    template <typename type>
    std::optional<type> read(const std::vector<std::byte> &bytes) {
        byte_reader reader(bytes);
        type value{};
        reader.exchange(value);

        return reader.has_failed() || !reader.get_remaining_bytes().empty() ? std::nullopt : std::optional<type>(std::in_place, value);
    }

    /// For a list or a value that can be absent.
    template <typename type>
    std::optional<type> read_with_values(const std::vector<std::byte> &bytes) {
        byte_reader reader(bytes);
        type value{};
        reader.exchange(value, [&reader](auto &inner_value) { reader.exchange(inner_value); });

        return reader.has_failed() || !reader.get_remaining_bytes().empty() ? std::nullopt : std::optional<type>(std::in_place, value);
    }

    /// Whether each value is the same after writing and reading it.
    template <typename type>
    void expect_same_values(const std::vector<type> &values) {
        for (const auto value : values) {
            byte_writer writer;
            writer.exchange(value);
            EXPECT_EQ(read<type>(writer.get_bytes()), value);
        }
    }

    /// Whether every value of the enum can be read, and the number after the last one cannot.
    template <typename type>
    void expect_enum(const size_t count) {
        for (size_t number = 0; number < count; ++number) {
            EXPECT_EQ(read<type>({static_cast<std::byte>(number)}), static_cast<type>(number));
        }

        EXPECT_FALSE(read<type>({static_cast<std::byte>(count)}));
        EXPECT_FALSE(read<type>(create_bytes({0xFF})));
        EXPECT_FALSE(read<type>({}));
    }
}

TEST(byte_reader, smallest_and_largest_numbers) {
    expect_same_values<uint8_t>({0, 1, 127, 128, 255});
    expect_same_values<uint16_t>({0, 127, 128, 16'383, 16'384, 65'535});
    expect_same_values<uint32_t>({0, 1, std::numeric_limits<uint32_t>::max() - 1, std::numeric_limits<uint32_t>::max()});
    expect_same_values<uint64_t>({0, 1, uint64_t{1} << 63, std::numeric_limits<uint64_t>::max()});
    expect_same_values<int64_t>({0, 1, -1, std::numeric_limits<int64_t>::min(), std::numeric_limits<int64_t>::max()});
    expect_same_values<shade::function_number>({shade::function_number{0}, shade::function_number{std::numeric_limits<uint32_t>::max()}});
}

TEST(byte_reader, number_that_does_not_fit) {
    EXPECT_FALSE(read<uint8_t>(create_bytes({0x80, 0x02})));
    EXPECT_FALSE(read<uint16_t>(create_bytes({0x80, 0x80, 0x04})));
    EXPECT_FALSE(read<uint32_t>(create_bytes({0x80, 0x80, 0x80, 0x80, 0x10})));
    EXPECT_FALSE(read<shade::register_number>(create_bytes({0x80, 0x80, 0x80, 0x80, 0x10})));
    EXPECT_FALSE(read<uint64_t>(create_bytes({0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x02})));
    EXPECT_FALSE(read<uint64_t>(create_bytes({0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x80, 0x01})));
}

TEST(byte_reader, number_with_unneeded_bytes) {
    EXPECT_FALSE(read<uint32_t>(create_bytes({0x80, 0x00})));
    EXPECT_FALSE(read<uint32_t>(create_bytes({0x81, 0x80, 0x00})));
}

TEST(byte_reader, number_without_an_end) {
    EXPECT_FALSE(read<uint32_t>({}));
    EXPECT_FALSE(read<uint32_t>(create_bytes({0x81})));
}

TEST(byte_reader, bool_is_0_or_1) {
    EXPECT_EQ(read<bool>(create_bytes({0})), false);
    EXPECT_EQ(read<bool>(create_bytes({1})), true);
    EXPECT_FALSE(read<bool>(create_bytes({2})));
    EXPECT_FALSE(read<bool>({}));
}

TEST(byte_reader, number_of_an_enum_exists) {
    expect_enum<shade::opcode>(static_cast<size_t>(shade::opcode::exit) + 1);
    expect_enum<shade::bytecode_type>(static_cast<size_t>(shade::bytecode_type::address) + 1);
    expect_enum<shade::c_type>(static_cast<size_t>(shade::c_type::structure) + 1);
    expect_enum<shade::external_function_kind>(static_cast<size_t>(shade::external_function_kind::host_value_release) + 1);
    expect_enum<shade::platform>(static_cast<size_t>(shade::platform::windows) + 1);
}

TEST(byte_reader, text) {
    expect_same_values<std::string>({"", "a", std::string("\0\xFF", 2), std::string(1000, 'x')});
    EXPECT_FALSE(read<std::string>(create_bytes({2, 'a'})));
    EXPECT_FALSE(read<std::string>(create_bytes({0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x01, 'a'})));
}

TEST(byte_reader, list) {
    EXPECT_EQ(read_with_values<std::vector<uint32_t>>(create_bytes({0})), std::vector<uint32_t>());
    EXPECT_EQ(read_with_values<std::vector<uint32_t>>(create_bytes({2, 1, 0x80, 0x01})), (std::vector<uint32_t>{1, 128}));
    EXPECT_FALSE(read_with_values<std::vector<uint32_t>>(create_bytes({2, 1})));
    EXPECT_FALSE(read_with_values<std::vector<uint32_t>>(create_bytes({2, 0x80, 0x01})));
}

TEST(byte_reader, count_of_a_list_is_checked_before_memory_is_requested) {
    auto bytes = create_bytes({0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0x01});
    byte_reader too_many(bytes);
    std::vector<uint64_t> list;
    too_many.exchange(list, [&too_many](uint64_t &element) { too_many.exchange(element); });
    EXPECT_TRUE(too_many.has_failed());
    EXPECT_EQ(list.capacity(), 0);

    //a count of 800 with as many bytes after it, of which the first element is wrong
    bytes = create_bytes({0xA0, 0x06});
    bytes.resize(bytes.size() + 800, std::byte{0xFF});
    byte_reader wrong_element(bytes);
    wrong_element.exchange(list, [&wrong_element](uint64_t &element) { wrong_element.exchange(element); });
    EXPECT_TRUE(wrong_element.has_failed());
    EXPECT_EQ(list.size(), 1);
    EXPECT_LE(list.capacity() * sizeof(uint64_t), 800);
}

TEST(byte_reader, value_that_can_be_absent) {
    EXPECT_EQ(read_with_values<std::optional<uint32_t>>(create_bytes({0})).value(), std::nullopt);
    EXPECT_EQ(read_with_values<std::optional<uint32_t>>(create_bytes({1, 5})).value(), std::optional<uint32_t>(5));
    EXPECT_FALSE(read_with_values<std::optional<uint32_t>>(create_bytes({1})));
    EXPECT_FALSE(read_with_values<std::optional<uint32_t>>(create_bytes({2, 5})));
}

TEST(byte_reader, register_and_position) {
    for (const auto number : {shade::register_number{0}, shade::register_number{127}, shade::register_number{std::numeric_limits<uint32_t>::max() - 1}, shade::no_register}) {
        byte_writer writer;
        writer.exchange_optional_number(number);
        byte_reader reader(writer.get_bytes());
        shade::register_number result{};
        reader.exchange_optional_number(result);

        EXPECT_FALSE(reader.has_failed());
        EXPECT_EQ(result, number);
    }
}

TEST(byte_reader, number_of_a_fixed_size) {
    byte_writer writer;
    writer.write_fixed(uint16_t{0xF102});
    writer.write_fixed(uint32_t{0xF3040506});
    writer.write_fixed(std::numeric_limits<uint64_t>::max() - 1);
    byte_reader reader(writer.get_bytes());

    EXPECT_EQ(reader.read_fixed<uint16_t>(), 0xF102);
    EXPECT_EQ(reader.read_fixed<uint32_t>(), 0xF3040506);
    EXPECT_EQ(reader.read_fixed<uint64_t>(), std::numeric_limits<uint64_t>::max() - 1);
    EXPECT_FALSE(reader.has_failed());
    EXPECT_EQ(reader.read_fixed<uint16_t>(), 0);
    EXPECT_TRUE(reader.has_failed());
}

TEST(byte_reader, nothing_is_read_after_a_mistake) {
    const auto bytes = create_bytes({2, 1, 1});
    byte_reader reader(bytes);
    bool value = false;
    reader.exchange(value);
    EXPECT_TRUE(reader.has_failed());

    uint32_t number = 5;
    reader.exchange(number);
    EXPECT_EQ(number, 0);
    EXPECT_TRUE(reader.has_failed());
    EXPECT_TRUE(reader.get_remaining_bytes().empty());
}
