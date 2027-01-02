//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_printer.hpp>
#include <shared/bytecode/bytecode_type.hpp>

#include "built_function.hpp"

using shade::bytecode_printer;
using shade::bytecode_type;
using shade::function_number;

TEST(bytecode_printer, function_with_blocks_and_slot) {
    built_function test({.parameters = {bytecode_type::i32, bytecode_type::i32}, .results = {bytecode_type::i32}});
    auto &builder = test.builder;
    builder.add_slot(4, 4);
    const auto second_is_larger = builder.add_block();
    const auto end = builder.add_block({bytecode_type::i32});

    const auto is_less = builder.comparisons.less_signed(test.parameter(0), test.parameter(1));
    builder.block_ends.branch(is_less, {.block = second_is_larger, .arguments = {}}, {.block = end, .arguments = {test.parameter(0)}});
    builder.set_block(second_is_larger);
    builder.block_ends.jump(end, {test.parameter(1)});
    builder.set_block(end);
    builder.block_ends.return_values({builder.get_parameter(end, 0)});

    EXPECT_EQ(test.find_error(), "");
    EXPECT_EQ(bytecode_printer::print(test.program, function_number{0}), R"(function 0 "test" (i32, i32) -> i32
  slot 0: size 4, alignment 4

  block 0 (%0: i32, %1: i32):
    %3 = less_signed i32 %0, %1
    branch %3, block 1, block 2(%0)

  block 1:
    jump block 2(%1)

  block 2 (%2: i32):
    return %2
)");
}

TEST(bytecode_printer, function_with_two_results) {
    built_function test({.parameters = {bytecode_type::address, bytecode_type::i64}, .results = {bytecode_type::address, bytecode_type::i64}});
    test.builder.block_ends.return_values({test.parameter(0), test.parameter(1)});

    EXPECT_EQ(bytecode_printer::print(test.program, function_number{0}), R"(function 0 "test" (address, i64) -> address, i64

  block 0 (%0: address, %1: i64):
    return %0, %1
)");
}

TEST(bytecode_printer, function_with_an_object) {
    built_function test({.parameters = {bytecode_type::i32}, .results = {bytecode_type::i32}, .has_object = true});
    test.builder.block_ends.return_values({test.builder.memory.load(bytecode_type::i32, test.parameter(1), 8)});

    EXPECT_EQ(test.find_error(), "");
    EXPECT_EQ(bytecode_printer::print(test.program, function_number{0}), R"(function 0 "test" (i32, object) -> i32

  block 0 (%0: i32, %1: address):
    %2 = load i32 %1, 8
    return %2
)");
}

TEST(bytecode_printer, function_that_reports_at_the_caller) {
    for (const auto &[results, text] : {std::pair{std::vector<bytecode_type>{}, "function 0 \"test\" (object), reports at the caller\n"}, std::pair{std::vector{bytecode_type::address}, "function 0 \"test\" (object) -> address, reports at the caller\n"}}) {
        built_function test({.results = results, .has_object = true});
        test.function().reports_at_caller = true;
        test.builder.block_ends.return_values(std::vector(results.size(), test.parameter(0)));

        EXPECT_EQ(test.find_error(), "");
        EXPECT_TRUE(bytecode_printer::print(test.program, function_number{0}).starts_with(text)) << text;
    }
}

TEST(bytecode_printer, macro) {
    built_function test({.results = {bytecode_type::address}, .has_object = true});
    test.function().is_macro = true;
    test.builder.block_ends.return_values({test.parameter(0)});

    EXPECT_EQ(test.find_error(), "");
    EXPECT_TRUE(bytecode_printer::print(test.program, function_number{0}).starts_with("function 0 \"test\" (object) -> address, macro\n"));
}

TEST(bytecode_printer, preserved_function) {
    for (const auto &[is_macro, text] : {std::pair{false, "function 0 \"test\" (), preserved\n"}, std::pair{true, "function 0 \"test\" (), macro, preserved\n"}}) {
        built_function test;
        test.function().is_macro = is_macro;
        test.function().is_preserved = true;
        test.builder.block_ends.return_values();

        EXPECT_EQ(test.find_error(), "");
        EXPECT_TRUE(bytecode_printer::print(test.program, function_number{0}).starts_with(text)) << text;
    }
}

TEST(bytecode_printer, kinds_of_builds) {
    EXPECT_EQ(bytecode_printer::print(shade::bytecode_program{.is_test_build = true}), "test build\n\n");
    EXPECT_EQ(bytecode_printer::print(shade::bytecode_program{.is_debug_build = true, .is_test_build = true}), "debug build\ntest build\n\n");
}

//the number is that in the list of all structs
TEST(bytecode_printer, preserved_structs) {
    shade::bytecode_program program;
    program.structs = {{.path = "a"}, {.path = "m::b", .is_preserved = true}, {.path = "box<i32>", .is_preserved = true}};
    EXPECT_EQ(bytecode_printer::print(program), "preserved structs:\n  1: \"m::b\"\n  2: \"box<i32>\"\n\n");

    program.structs = {{.path = "a"}};
    EXPECT_EQ(bytecode_printer::print(program), "");
}

TEST(bytecode_printer, all_functions_of_a_program) {
    built_function test;
    test.builder.block_ends.return_values();
    test.program.functions.push_back({.name = "other"});
    shade::function_builder other(test.program, function_number{1});
    other.block_ends.return_values();

    EXPECT_EQ(bytecode_printer::print(test.program), R"(function 0 "test" ()

  block 0:
    return

function 1 "other" ()

  block 0:
    return
)");
}

/// The example in /docs/compiler/code-generation/translation.md#example.
TEST(bytecode_printer, parts_of_a_program) {
    built_function test;
    test.builder.block_ends.return_values();
    auto &program = test.program;
    program.is_debug_build = true;
    program.start_function = function_number{0};
    program.end_function = function_number{0};
    program.files = {"main.shade", "folder\\a.shade"};
    program.module_variables = {{.path = "a::count", .size = 4, .alignment = 4}};
    program.constant_data = {"hello\n", ""};
    program.external_functions = {{.declaration = {.path = "print"}, .signature = {.parameters = {bytecode_type::address, bytecode_type::i64}}}};
    program.signatures = {{.parameters = {bytecode_type::i32}, .results = {bytecode_type::i32}}, {}};
    program.simd_rows = {{{0, 4, 1, 5}, {255, 16}}};

    EXPECT_EQ(bytecode_printer::print(program), R"(debug build
start function: 0
end function: 0

files:
  0: "main.shade"
  1: "folder\\a.shade"

module variables:
  0: "a::count", size 4, alignment 4

constant data:
  0: "hello\n"
  1: ""

external functions:
  0: "print" (address, i64)

signatures:
  0: (i32) -> i32
  1: ()

simd data:
  0: 00 04 01 05
  1: ff 10

function 0 "test" ()

  block 0:
    return
)");
}

TEST(bytecode_printer, function_with_a_loop) {
    built_function test({.parameters = {bytecode_type::i32}, .results = {bytecode_type::i32}});
    test.function().name = "sum";
    auto &builder = test.builder;
    const auto n = builder.add_slot(4, 4);
    const auto total = builder.add_slot(4, 4);
    const auto condition = builder.add_block();
    const auto body = builder.add_block();
    const auto end = builder.add_block();

    builder.memory.store(builder.constants.slot_address(n), test.parameter(0));
    const auto total_at_start = builder.constants.slot_address(total);
    builder.memory.store(total_at_start, builder.constants.integer(bytecode_type::i32, 0));
    builder.block_ends.jump(condition);

    builder.set_block(condition);
    const auto current_n = builder.memory.load(bytecode_type::i32, builder.constants.slot_address(n));
    const auto zero = builder.constants.integer(bytecode_type::i32, 0);
    builder.block_ends.branch(builder.comparisons.less_signed(zero, current_n), {.block = body, .arguments = {}}, {.block = end, .arguments = {}});

    builder.set_block(body);
    const auto total_address = builder.constants.slot_address(total);
    const auto old_total = builder.memory.load(bytecode_type::i32, total_address);
    const auto added = builder.memory.load(bytecode_type::i32, builder.constants.slot_address(n));
    builder.memory.store(total_address, builder.integers.add(old_total, added));
    const auto n_address = builder.constants.slot_address(n);
    const auto old_n = builder.memory.load(bytecode_type::i32, n_address);
    builder.memory.store(n_address, builder.integers.subtract(old_n, builder.constants.integer(bytecode_type::i32, 1)));
    builder.block_ends.jump(condition);

    builder.set_block(end);
    builder.block_ends.return_values({builder.memory.load(bytecode_type::i32, builder.constants.slot_address(total))});

    EXPECT_EQ(test.find_error(), "");
    EXPECT_EQ(bytecode_printer::print(test.program, function_number{0}), R"(function 0 "sum" (i32) -> i32
  slot 0: size 4, alignment 4
  slot 1: size 4, alignment 4

  block 0 (%0: i32):
    %1 = slot_address 0
    store i32 %1, 0, %0
    %2 = slot_address 1
    %3 = constant i32 0
    store i32 %2, 0, %3
    jump block 1

  block 1:
    %4 = slot_address 0
    %5 = load i32 %4, 0
    %6 = constant i32 0
    %7 = less_signed i32 %6, %5
    branch %7, block 2, block 3

  block 2:
    %8 = slot_address 1
    %9 = load i32 %8, 0
    %10 = slot_address 0
    %11 = load i32 %10, 0
    %12 = add i32 %9, %11
    store i32 %8, 0, %12
    %13 = slot_address 0
    %14 = load i32 %13, 0
    %15 = constant i32 1
    %16 = subtract i32 %14, %15
    store i32 %13, 0, %16
    jump block 1

  block 3:
    %17 = slot_address 1
    %18 = load i32 %17, 0
    return %18
)");
}
