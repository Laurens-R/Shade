//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include <gtest/gtest.h>

#include <runtime/program_checker.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/limits.hpp>

#include "../bytecode/built_function.hpp"

using shade::bytecode_type;
using shade::function_number;
using shade::load_error;
using shade::load_error_kind;
using shade::program_checker;

TEST(program_checker, correct_program) {
    built_function test;
    test.builder.block_ends.return_values();
    test.program.start_function = function_number{0};

    EXPECT_TRUE(program_checker::find_errors(test.program).empty());
    EXPECT_TRUE(program_checker::find_errors({}).empty());
}

TEST(program_checker, all_errors_are_returned) {
    built_function test;
    test.program.functions.push_back({.name = "other"});
    test.program.start_function = function_number{5};

    const std::vector<load_error> expected = {
        {.kind = load_error_kind::invalid_bytecode, .text = "Block 0: The block has no instructions.", .path = "test"},
        {.kind = load_error_kind::invalid_bytecode, .text = "The function has no blocks.", .path = "other"},
        {.kind = load_error_kind::invalid_bytecode, .text = "The start function does not exist.", .path = ""}
    };
    EXPECT_EQ(program_checker::find_errors(test.program), expected);
}

TEST(program_checker, wrong_external_function) {
    built_function test;
    test.builder.block_ends.return_values();
    test.program.external_functions = {{.kind = shade::external_function_kind::c_library, .declaration = {.path = "sin"}}};

    const std::vector<load_error> expected = {{.kind = load_error_kind::invalid_bytecode, .text = "External function \"sin\": A function of C must have a library.", .path = ""}};
    EXPECT_EQ(program_checker::find_errors(test.program), expected);
}

TEST(program_checker, size_of_a_function) {
    built_function test;

    for (size_t index = 1; index < 32'768; ++index) {
        test.builder.constants.boolean(true);
    }

    test.builder.block_ends.return_values();
    EXPECT_TRUE(program_checker::find_errors(test.program).empty());

    built_function too_large;

    for (size_t index = 0; index < 32'768; ++index) {
        too_large.builder.constants.boolean(true);
    }

    too_large.builder.block_ends.return_values();
    const std::vector<load_error> expected = {{.kind = load_error_kind::invalid_bytecode, .text = "The function is too large. The size is 32769, and at most 32768 is possible.", .path = "test"}};
    EXPECT_EQ(program_checker::find_errors(too_large.program), expected);
}

TEST(program_checker, size_of_a_program) {
    built_function test;

    for (size_t index = 1; index < 32'768; ++index) {
        test.builder.constants.boolean(true);
    }

    test.builder.block_ends.return_values();

    //each function counts as 8 more, so 127 functions of the largest size leave room for one with 31,744 instructions
    const auto function = test.function();
    test.program.functions.assign(127, function);
    built_function last;

    for (size_t index = 1; index < 31'744; ++index) {
        last.builder.constants.boolean(true);
    }

    last.builder.block_ends.return_values();
    test.program.functions.push_back(last.function());
    EXPECT_TRUE(program_checker::find_errors(test.program).empty());

    built_function small;
    small.builder.block_ends.return_values();
    test.program.functions.push_back(small.function());
    const std::vector<load_error> expected = {{.kind = load_error_kind::invalid_bytecode, .text = "The program is too large. The size is 4194313, and at most 4194304 is possible.", .path = ""}};
    EXPECT_EQ(program_checker::find_errors(test.program), expected);
}

TEST(program_checker, program_with_many_empty_functions) {
    //each one is a return, and 8 for the function itself. The last one has 7 more instructions, which makes it exactly the largest program.
    built_function test;
    test.builder.block_ends.return_values();
    const auto empty = test.function();
    built_function last;

    for (size_t index = 0; index < 7; ++index) {
        last.builder.constants.boolean(true);
    }

    last.builder.block_ends.return_values();
    test.program.functions.assign(466'032, empty);
    test.program.functions.push_back(last.function());
    EXPECT_TRUE(program_checker::find_errors(test.program).empty());

    test.program.functions.push_back(empty);
    const std::vector<load_error> expected = {{.kind = load_error_kind::invalid_bytecode, .text = "The program is too large. The size is 4194313, and at most 4194304 is possible.", .path = ""}};
    EXPECT_EQ(program_checker::find_errors(test.program), expected);
}

TEST(program_checker, size_of_the_variables_of_modules) {
    built_function test;
    test.builder.block_ends.return_values();
    test.program.module_variables = {{.path = "a", .size = shade::limits::maximum_module_variables_size - 8, .alignment = 1}, {.path = "b", .size = 8, .alignment = 8}};
    EXPECT_TRUE(program_checker::find_errors(test.program).empty());

    test.program.module_variables[0].size++;
    const std::vector<load_error> expected = {{.kind = load_error_kind::invalid_bytecode, .text = "The variables of the modules are too large. At most 1073741824 bytes are possible.", .path = "b"}};
    EXPECT_EQ(program_checker::find_errors(test.program), expected);
}

TEST(program_checker, alignment_of_the_variables_of_modules) {
    for (const size_t alignment : {1, 2, 4, 8, 16}) {
        const shade::bytecode_program program{.module_variables = {{.path = "a", .size = 8, .alignment = alignment}}};
        EXPECT_TRUE(program_checker::find_errors(program).empty()) << alignment;
    }

    const std::string text = "The alignment of the variable is wrong. It must be a power of two, and at most 16.";

    for (const size_t alignment : {size_t{0}, size_t{3}, size_t{6}, size_t{32}, SIZE_MAX}) {
        const shade::bytecode_program program{.module_variables = {{.path = "a", .size = 8, .alignment = 8}, {.path = "b", .size = 8, .alignment = alignment}, {.path = "c", .size = 8, .alignment = alignment}}};
        const std::vector<load_error> expected = {{.kind = load_error_kind::invalid_bytecode, .text = text, .path = "b"}, {.kind = load_error_kind::invalid_bytecode, .text = text, .path = "c"}};
        EXPECT_EQ(program_checker::find_errors(program), expected) << alignment;
    }
}

TEST(program_checker, wrong_host_function) {
    shade::bytecode_program program;
    program.external_functions = {{.declaration = {.path = "draw", .parameter_types = {"ref i32"}}, .signature = {.parameters = {bytecode_type::address}}}};

    const std::vector<load_error> expected = {{.kind = load_error_kind::invalid_bytecode, .text = "External function \"draw\": The signature does not fit the types of the declaration.", .path = ""}};
    EXPECT_EQ(program_checker::find_errors(program), expected);
}

TEST(program_checker, alignment_of_stack_slots) {
    built_function test;
    test.builder.block_ends.return_values();

    for (const size_t alignment : {1, 2, 4, 8, 16}) {
        test.builder.add_slot(alignment, alignment);
    }

    EXPECT_TRUE(program_checker::find_errors(test.program).empty());

    const std::vector<load_error> expected = {{.kind = load_error_kind::invalid_bytecode, .text = "The alignment of stack slot 1 is wrong. It must be a power of two, and at most 16.", .path = "test"}};

    for (const size_t alignment : {size_t{0}, size_t{3}, size_t{6}, size_t{32}, SIZE_MAX}) {
        test.function().slots[1].alignment = alignment;
        EXPECT_EQ(program_checker::find_errors(test.program), expected) << alignment;
    }
}

TEST(program_checker, constant_data_is_utf_8) {
    shade::bytecode_program program{.constant_data = {"", "\xC3\xA9", "\xF0\x9F\x98\x80"}};
    EXPECT_TRUE(program_checker::find_errors(program).empty());

    //the first byte of a character without the rest, and a byte that never exists
    program.constant_data = {"a", "\xC3", "b", "c\xFF"};
    const std::vector<load_error> expected = {
        {.kind = load_error_kind::invalid_bytecode, .text = "Text 1 of the constant data is not valid UTF-8.", .path = ""},
        {.kind = load_error_kind::invalid_bytecode, .text = "Text 3 of the constant data is not valid UTF-8.", .path = ""}
    };
    EXPECT_EQ(program_checker::find_errors(program), expected);
}

TEST(program_checker, simd_needs_a_processor_that_supports_it) {
    built_function without;
    without.builder.block_ends.return_values();
    EXPECT_TRUE(program_checker::find_errors(without.program, {.supports_code = true, .supports_simd = false}).empty());

    //the type of the largest and of the smallest value, which both need it
    for (const auto type : {bytecode_type::f32x4, bytecode_type::i8x32}) {
        built_function test({.parameters = {type}});
        test.builder.block_ends.return_values();
        EXPECT_TRUE(program_checker::find_errors(test.program, {.supports_code = true, .supports_simd = true}).empty());

        const std::vector<load_error> expected = {{.kind = load_error_kind::processor_is_not_supported, .text = "The program uses SIMD, which needs a processor with AVX2.", .path = ""}};
        EXPECT_EQ(program_checker::find_errors(test.program, {.supports_code = true, .supports_simd = false}), expected);
    }
}

TEST(program_checker, every_program_needs_a_supported_processor) {
    const std::vector<load_error> expected = {{.kind = load_error_kind::processor_is_not_supported, .text = "Shade needs a processor with AVX.", .path = ""}};

    //a program with a SIMD type does not give a second error
    for (const auto type : {bytecode_type::i64, bytecode_type::f32x4}) {
        built_function test({.parameters = {type}});
        test.builder.block_ends.return_values();
        EXPECT_EQ(program_checker::find_errors(test.program, {.supports_code = false, .supports_simd = false}), expected);
    }
}
