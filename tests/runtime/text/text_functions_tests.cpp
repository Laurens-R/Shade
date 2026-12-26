//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <string>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/backend/runtime_function_table.hpp>
#include <runtime/memory/memory_functions.hpp>
#include <runtime/memory/memory_manager.hpp>
#include <runtime/text/stored_string.hpp>
#include <runtime/text/text_functions.hpp>
#include <shared/bytecode/runtime_function.hpp>
#include <shared/limits.hpp>

#include "created_text.hpp"

using namespace std::string_view_literals;
using shade::runtime_function;
using shade::stored_string;

namespace {
    /// The functions as the generated code finds them.
    struct called_functions {
        shade::memory_manager memory{nullptr};
        shade::runtime_function_table table = create_table(memory);

        static shade::runtime_function_table create_table(shade::memory_manager &memory) {
            auto table = shade::memory_functions::create_table(memory);
            shade::text_functions::add(table);

            return table;
        }

        template <typename result, typename... types>
        result call(const runtime_function function, const types... arguments) {
            return reinterpret_cast<result (*)(void *, types...)>(table.addresses[static_cast<size_t>(function)])(table.context, arguments...);
        }

        uint32_t get_character(const std::string_view text, const uint64_t index) {
            return call<uint32_t>(runtime_function::get_character, refer_to(text).address, text.length(), index);
        }

        uint64_t get_character_bytes(const std::string_view text, const uint64_t count) {
            return call<uint64_t>(runtime_function::get_character_bytes, refer_to(text).address, text.length(), count);
        }

        uint64_t read_character(const std::string_view text) {
            return call<uint64_t>(runtime_function::read_character, refer_to(text).address, text.length());
        }

        /// The text that a function writes for a value. Nothing after it can change.
        template <typename type>
        std::string write(const runtime_function function, const type value) {
            std::array<char, shade::limits::loose_text_size> place;
            place.fill('#');
            const auto length = call<uint64_t>(function, place.data(), value);

            for (size_t index = length; index < place.size(); index++) {
                EXPECT_EQ(place[index], '#');
            }

            return {place.data(), length};
        }
    };

    constexpr uint64_t pack(const uint64_t character, const uint64_t byte_count) {
        return character | byte_count << 32;
    }
}

TEST(text_functions, table_has_every_function) {
    const called_functions functions;

    for (const auto address : functions.table.addresses) {
        EXPECT_NE(address, 0);
    }
}

TEST(text_functions, create_and_join) {
    called_functions functions;
    const auto text = refer_to("h\u00E9");
    const std::array list = {text, refer_to("!")};
    const uint64_t origin = 1;

    expect_text(functions.call<uint64_t>(runtime_function::create_text, text.address, text.length, uint64_t{2}, origin), "h\u00E9", 2);
    expect_text(functions.call<uint64_t>(runtime_function::join_texts, list.data(), uint64_t{2}, uint64_t{4}, uint64_t{3}, origin), "h\u00E9!", 3);

    functions.memory.set_limit(0);
    EXPECT_EQ(functions.call<uint64_t>(runtime_function::create_text, text.address, text.length, uint64_t{2}, origin), 0);
    EXPECT_EQ(functions.call<uint64_t>(runtime_function::join_texts, list.data(), uint64_t{2}, uint64_t{4}, uint64_t{3}, origin), 0);
}

TEST(text_functions, compare) {
    called_functions functions;
    const auto left = refer_to("a");
    const auto right = refer_to("\u00E9");
    const auto are_equal = [&](const stored_string &first, const stored_string &second) {
        return functions.call<uint64_t>(runtime_function::equal_texts, first.address, first.length, second.address, second.length);
    };

    EXPECT_EQ(are_equal(left, left), 1);
    EXPECT_EQ(are_equal(left, right), 0);
    EXPECT_EQ(are_equal({}, {}), 1);
    EXPECT_EQ(are_equal({}, refer_to("")), 0);
    EXPECT_LT(functions.call<int32_t>(runtime_function::compare_texts, left.address, left.length, right.address, right.length), 0);
    EXPECT_GT(functions.call<int32_t>(runtime_function::compare_texts, right.address, right.length, left.address, left.length), 0);
    EXPECT_EQ(functions.call<int32_t>(runtime_function::compare_texts, left.address, left.length, left.address, left.length), 0);
}

TEST(text_functions, create_text_of_c) {
    called_functions functions;
    const auto create = [&](stored_string &place, const char *const text) {
        return functions.call<uint64_t>(runtime_function::create_text_of_c, &place, text, uint64_t{1});
    };
    stored_string place;

    EXPECT_EQ(create(place, "h\u00E9llo"), 1);
    EXPECT_EQ(place.length, 6);
    expect_text(place.address, "h\u00E9llo", 5);

    EXPECT_EQ(create(place, "\xE9t\xE9"), 1);
    EXPECT_EQ(place.length, 7);
    expect_text(place.address, "\uFFFDt\uFFFD", 3);

    //an empty text is not null
    EXPECT_EQ(create(place, ""), 1);
    EXPECT_EQ(place.length, 0);
    expect_text(place.address, "", 0);

    EXPECT_EQ(create(place, nullptr), 1);
    EXPECT_EQ(place.address, 0);
    EXPECT_EQ(place.length, 0);
    EXPECT_EQ(functions.memory.get_usage().block_count, 3);

    functions.memory.set_limit(0);
    place = {.address = 1, .length = 1};
    EXPECT_EQ(create(place, "a"), 0);
    EXPECT_EQ(place.address, 0);
    EXPECT_EQ(create(place, "\xFF"), 0);
    //null needs no memory
    EXPECT_EQ(create(place, nullptr), 1);
}

TEST(text_functions, get_character) {
    called_functions functions;
    const std::string_view text = "a\u0080\u07FF\u0800\uFFFF\U00010000\U0010FFFF\0z"sv;
    const uint32_t characters[] = {'a', 0x80, 0x7FF, 0x800, 0xFFFF, 0x10000, 0x10FFFF, 0, 'z'};

    for (size_t index = 0; index < std::size(characters); index++) {
        EXPECT_EQ(functions.get_character(text, index), characters[index]);
    }

    //outside the text
    EXPECT_EQ(functions.get_character(text, std::size(characters)), 0xFFFD);
    EXPECT_EQ(functions.get_character(text, ~uint64_t{0}), 0xFFFD);
    EXPECT_EQ(functions.get_character("", 0), 0xFFFD);
    EXPECT_EQ(functions.get_character("abc", 2), 'c');
    //C has changed the text, which ends in the middle of a character
    EXPECT_EQ(functions.get_character(std::string_view("ab\U0001F600").substr(0, 4), 2), 0xFFFD);
}

TEST(text_functions, get_character_bytes) {
    called_functions functions;
    const std::string_view text = "a\u00E9\u20AC\U0001F600z";
    const uint64_t sizes[] = {0, 1, 3, 6, 10, 11, 11};

    for (size_t count = 0; count < std::size(sizes); count++) {
        EXPECT_EQ(functions.get_character_bytes(text, count), sizes[count]);
    }

    EXPECT_EQ(functions.get_character_bytes("", 0), 0);
    EXPECT_EQ(functions.get_character_bytes("abc", ~uint64_t{0}), 3);
}

TEST(text_functions, read_character) {
    called_functions functions;

    EXPECT_EQ(functions.read_character("az"), pack('a', 1));
    EXPECT_EQ(functions.read_character("\0a"sv), pack(0, 1));
    EXPECT_EQ(functions.read_character("\u0080z"), pack(0x80, 2));
    EXPECT_EQ(functions.read_character("\u07FF"), pack(0x7FF, 2));
    EXPECT_EQ(functions.read_character("\u0800z"), pack(0x800, 3));
    EXPECT_EQ(functions.read_character("\uFFFF"), pack(0xFFFF, 3));
    EXPECT_EQ(functions.read_character("\U00010000z"), pack(0x10000, 4));
    EXPECT_EQ(functions.read_character("\U0010FFFF"), pack(0x10FFFF, 4));
    //not valid, and only 3 of the 4 bytes are left
    EXPECT_EQ(functions.read_character("\x80z"), pack(0xFFFD, 1));
    EXPECT_EQ(functions.read_character(std::string_view("\U0001F600").substr(0, 3)), pack(0xFFFD, 3));
    EXPECT_EQ(functions.read_character(""), pack(0xFFFD, 0));
}

TEST(text_functions, write_character) {
    called_functions functions;
    const auto write = [&](const uint32_t character) { return functions.write(runtime_function::write_character, character); };

    EXPECT_EQ(write(0), "\0"sv);
    EXPECT_EQ(write('a'), "a");
    EXPECT_EQ(write(0xE9), "\u00E9");
    EXPECT_EQ(write(0x20AC), "\u20AC");
    EXPECT_EQ(write(0x10FFFF), "\U0010FFFF");

    for (const uint32_t invalid : {0xD800u, 0xDFFFu, 0x110000u, 0xFFFFFFFFu}) {
        EXPECT_EQ(write(invalid), "\uFFFD");
    }
}

TEST(text_functions, write_numbers) {
    called_functions functions;
    const auto write_integer = [&](const int64_t value) { return functions.write(runtime_function::write_integer, value); };
    const auto write_unsigned = [&](const uint64_t value) { return functions.write(runtime_function::write_unsigned, value); };
    const auto write_f32 = [&](const float value) { return functions.write(runtime_function::write_f32, value); };
    const auto write_f64 = [&](const double value) { return functions.write(runtime_function::write_f64, value); };

    EXPECT_EQ(write_integer(std::numeric_limits<int64_t>::min()), "-9223372036854775808");
    EXPECT_EQ(write_integer(std::numeric_limits<int64_t>::max()), "9223372036854775807");
    EXPECT_EQ(write_integer(-1), "-1");
    EXPECT_EQ(write_unsigned(0), "0");
    EXPECT_EQ(write_unsigned(std::numeric_limits<uint64_t>::max()), "18446744073709551615");
    EXPECT_EQ(write_f32(0.1F), "0.1");
    EXPECT_EQ(write_f32(std::numeric_limits<float>::lowest()), "-3.4028235e+38");
    EXPECT_EQ(write_f32(std::numeric_limits<float>::denorm_min()), "1e-45");
    EXPECT_EQ(write_f64(static_cast<double>(0.1F)), "0.10000000149011612");
    EXPECT_EQ(write_f64(2.0), "2.0");
    EXPECT_EQ(write_f64(1.0 / 3), "0.3333333333333333");
    EXPECT_EQ(write_f64(std::numeric_limits<double>::lowest()), "-1.7976931348623157e+308");
    EXPECT_EQ(write_f64(-std::numeric_limits<double>::min()), "-2.2250738585072014e-308");
    EXPECT_EQ(write_f64(-std::numeric_limits<double>::infinity()), "-inf");
    EXPECT_EQ(write_f64(std::numeric_limits<double>::quiet_NaN()), "nan");
}
