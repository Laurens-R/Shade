//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <iterator>
#include <source_location>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <runtime/memory/memory_usage.hpp>
#include <runtime/runtime.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/runtime_error_kind.hpp>
#include <shared/bytecode/runtime_function.hpp>
#include <shared/limits.hpp>

#include "../../bytecode/built_function.hpp"

using shade::bytecode_type;
using shade::register_number;
using shade::runtime_function;

namespace {
    /// The start function of a program, with the calls on line 12.
    struct built_program : built_function {
        explicit built_program(std::vector<std::string> texts) {
            program.start_function = shade::function_number{0};
            program.constant_data = std::move(texts);
            program.is_debug_build = true;
            set_position();
        }

        register_number integer(const uint64_t value) {
            return builder.constants.integer(bytecode_type::i64, value);
        }

        register_number call(const runtime_function function, const std::vector<register_number> &arguments) {
            return builder.calls.call_runtime(function, arguments).front();
        }

        register_number data(const size_t number) {
            return builder.constants.data_address(shade::create_number<shade::data_number>(number));
        }

        /// The address of new memory for the text of a number or character.
        register_number loose_text() {
            return builder.constants.slot_address(builder.add_slot(shade::limits::loose_text_size, 8));
        }

        /// Ends the program with an error on the line of the call if the values are not the same.
        void expect_equal(const register_number value, const register_number expected, const std::source_location place = std::source_location::current()) {
            builder.set_position({.file = shade::file_number{0}, .line = place.line()});
            builder.checks.check(builder.comparisons.equal(value, expected), shade::runtime_error_kind::negative_size);
        }

        /// The error of the program, or an empty text.
        std::string run(shade::runtime &runtime) {
            builder.block_ends.return_values();
            EXPECT_EQ(find_error(), "");
            EXPECT_TRUE(runtime.load(program));
            const auto result = runtime.run();

            return result ? "" : result.error().what();
        }
    };
}

TEST(text_programs, join_a_literal_and_a_number) {
    built_program test({"h\u00E9: ", "h\u00E9: -12.5!"});
    auto &builder = test.builder;
    const auto number = test.loose_text();
    const auto length = test.call(runtime_function::write_f64, {number, builder.constants.floating_point(bytecode_type::f64, -12.5)});
    const auto character = test.loose_text();
    const auto character_length = test.call(runtime_function::write_character, {character, builder.constants.integer(bytecode_type::i32, '!')});
    const auto list = builder.constants.slot_address(builder.add_slot(48, 8));
    const std::pair<register_number, register_number> parts[] = {{test.data(0), test.integer(5)}, {number, length}, {character, character_length}};

    for (uint64_t index = 0; index < std::size(parts); index++) {
        builder.memory.store(list, parts[index].first, index * 16);
        builder.memory.store(list, parts[index].second, index * 16 + 8);
    }

    const auto text = test.call(runtime_function::join_texts, {list, test.integer(3), test.integer(11), test.integer(10)});
    builder.checks.check(builder.comparisons.not_equal(text, builder.constants.address(0)), shade::runtime_error_kind::no_memory_left);
    const auto is_equal = test.call(runtime_function::equal_texts, {text, test.integer(11), test.data(1), test.integer(11)});
    test.expect_equal(is_equal, builder.constants.boolean(true));
    const auto block = builder.constants.offset_address(text, -uint64_t{16});
    test.expect_equal(builder.memory.load(bytecode_type::i64, block), test.integer(1));
    test.expect_equal(builder.memory.load(bytecode_type::i64, block, 8), test.integer(10));
    builder.calls.call_runtime(runtime_function::free_block, {block});

    shade::runtime runtime;
    EXPECT_EQ(test.run(runtime), "");
    EXPECT_EQ(runtime.get_memory_usage(), (shade::memory_usage{.bytes = 0, .block_count = 0, .highest_bytes = 28}));
}

TEST(text_programs, every_function_gets_its_arguments_and_gives_its_result) {
    built_program test({"a\u00E9z", "\u00E9", "0.1", "-5", "18446744073709551611"});
    auto &builder = test.builder;
    const auto text = test.data(0);
    const auto length = test.integer(4);
    const auto expect_text = [&](const register_number written, const register_number written_length, const size_t expected, const uint64_t expected_length) {
        const auto is_equal = test.call(runtime_function::equal_texts, {written, written_length, test.data(expected), test.integer(expected_length)});
        test.expect_equal(is_equal, builder.constants.boolean(true));
    };

    test.expect_equal(test.call(runtime_function::get_character, {text, length, test.integer(1)}), builder.constants.integer(bytecode_type::i32, 0xE9));
    test.expect_equal(test.call(runtime_function::get_character_bytes, {text, length, test.integer(2)}), test.integer(3));
    const auto second = builder.constants.offset_address(text, 1);
    test.expect_equal(test.call(runtime_function::read_character, {second, test.integer(3)}), test.integer(uint64_t{2} << 32 | 0xE9));

    const auto part = test.call(runtime_function::create_text, {second, test.integer(2), test.integer(1)});
    expect_text(part, test.integer(2), 1, 2);
    const auto order = test.call(runtime_function::compare_texts, {text, length, part, test.integer(2)});
    test.expect_equal(builder.comparisons.less_signed(order, builder.constants.integer(bytecode_type::i32, 0)), builder.constants.boolean(true));

    const auto place = builder.constants.slot_address(builder.add_slot(16, 8));
    test.expect_equal(test.call(runtime_function::create_text_of_c, {place, text}), builder.constants.boolean(true));
    expect_text(builder.memory.load(bytecode_type::address, place), builder.memory.load(bytecode_type::i64, place, 8), 0, 4);

    const auto written = test.loose_text();
    expect_text(written, test.call(runtime_function::write_f32, {written, builder.constants.floating_point(bytecode_type::f32, 0.1)}), 2, 3);
    expect_text(written, test.call(runtime_function::write_integer, {written, test.integer(-uint64_t{5})}), 3, 2);
    expect_text(written, test.call(runtime_function::write_unsigned, {written, test.integer(-uint64_t{5})}), 4, 20);

    shade::runtime runtime;
    EXPECT_EQ(test.run(runtime), "");
    //the texts that `create_text` and `create_text_of_c` made are left, with the line of the call
    EXPECT_EQ(runtime.get_memory_usage().block_count, 2);
    EXPECT_TRUE(runtime.end());
    EXPECT_FALSE(runtime.get_memory_origins().empty());
}

TEST(text_programs, count_of_a_literal) {
    //the program shares the text of a literal, and can do that more than once
    for (const bool is_debug_build : {true, false}) {
        built_program test({"text"});
        test.program.is_debug_build = is_debug_build;
        auto &builder = test.builder;
        const auto header = builder.constants.offset_address(test.data(0), -uint64_t{16});

        for (uint64_t count = 0; count < 3; count++) {
            const auto old_count = builder.memory.load(bytecode_type::i64, header);
            test.expect_equal(old_count, test.integer((uint64_t{1} << 62) + count));
            builder.memory.store(header, builder.integers.add(old_count, test.integer(1)));
        }

        shade::runtime runtime;
        EXPECT_EQ(test.run(runtime), "");
        EXPECT_EQ(runtime.get_memory_usage().highest_bytes, 0);
    }
}

TEST(text_programs, no_memory_left) {
    built_program test({"text"});
    const auto text = test.call(runtime_function::create_text, {test.data(0), test.integer(4), test.integer(4)});
    test.builder.checks.check(test.builder.comparisons.not_equal(text, test.builder.constants.address(0)), shade::runtime_error_kind::no_memory_left);

    shade::runtime runtime;
    runtime.set_memory_limit(20);
    EXPECT_EQ(test.run(runtime), "main.shade:12: There is no memory left.");
}

TEST(text_programs, text_part_out_of_bounds) {
    built_program test({});
    test.builder.checks.check(test.builder.constants.boolean(false), shade::runtime_error_kind::text_part_out_of_bounds);

    shade::runtime runtime;
    EXPECT_EQ(test.run(runtime), "main.shade:12: The text does not have this part.");
}
