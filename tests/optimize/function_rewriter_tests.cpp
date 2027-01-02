//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <array>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/function_rewriter.hpp>
#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/runtime_function.hpp>
#include <tests/bytecode/built_function.hpp>
#include <tests/optimize/optimized_function.hpp>

using shade::bytecode_function;
using shade::bytecode_type;
using shade::function_rewriter;

TEST(function_rewriter, registers_of_a_call_keep_following_each_other) {
    built_function test({.results = {bytecode_type::i64}});
    test.program.functions.push_back({.name = "pair", .signature = {.results = {bytecode_type::address, bytecode_type::i64}}});
    test.set_position();
    test.builder.constants.boolean(true);
    const auto results = test.builder.calls.call(shade::function_number{1}, {});
    test.builder.block_ends.return_values({results[1]});

    const auto remove_constant = [](bytecode_function &function) {
        function.blocks[0].instructions.erase(function.blocks[0].instructions.begin());
    };

    expect_optimized(test.program, remove_constant, R"(

  block 0:
    %0, %1 = call 1 at 0:12
    return %1
)");
}

TEST(function_rewriter, blocks_in_another_order) {
    built_function test({.parameters = {bytecode_type::boolean}});
    auto &builder = test.builder;
    const auto left = builder.add_block();
    const auto right = builder.add_block();
    builder.block_ends.branch(test.parameter(0), {left}, {right});
    builder.set_block(left);
    builder.block_ends.jump(right);
    builder.set_block(right);
    builder.block_ends.return_values();

    expect_optimized(test.program, [](bytecode_function &function) {
        function_rewriter::order_blocks(function, std::array{shade::block_number{0}, shade::block_number{2}, shade::block_number{1}});
    }, R"(

  block 0 (%0: bool):
    branch %0, block 2, block 1

  block 1:
    return

  block 2:
    jump block 1
)");
}

TEST(function_rewriter, kept_blocks_get_new_numbers) {
    built_function test({.parameters = {bytecode_type::i32}, .results = {bytecode_type::i32}});
    const auto removed = test.builder.add_block({bytecode_type::i32});
    const auto end = test.builder.add_block({bytecode_type::i32});
    test.builder.block_ends.jump(end, {test.parameter(0)});
    test.builder.set_block(removed);
    test.builder.block_ends.jump(end, {test.builder.get_parameter(removed, 0)});
    test.builder.set_block(end);
    test.builder.block_ends.return_values({test.builder.get_parameter(end, 0)});

    const auto remove_block = [](bytecode_function &function) {
        function_rewriter::keep_blocks(function, {true, false, true});
    };

    expect_optimized(test.program, remove_block, R"(

  block 0 (%0: i32):
    jump block 1(%0)

  block 1 (%1: i32):
    return %1
)");
}

TEST(function_rewriter, positions_without_a_use_are_gone) {
    built_function test({.parameters = {bytecode_type::address}});
    test.program.files = {"main.shade"};

    for (const uint32_t line : {1, 2, 3}) {
        test.builder.set_position({.file = shade::file_number{0}, .line = line});
        test.builder.checks.check_null(test.parameter(0));
    }

    test.builder.block_ends.return_values();

    const auto remove_second = [](bytecode_function &function) {
        function.blocks[0].instructions.erase(function.blocks[0].instructions.begin() + 1);
    };

    expect_optimized(test.program, remove_second, R"(

  block 0 (%0: address):
    check_null %0 at 0:1
    check_null %0 at 0:3
    return
)");
    EXPECT_EQ(test.function().positions.size(), 2);
}
