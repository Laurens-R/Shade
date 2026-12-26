//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/unused/unused_code_remover.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/runtime_function.hpp>
#include <tests/bytecode/built_function.hpp>
#include <tests/optimize/optimized_function.hpp>

using shade::bytecode_type;
using shade::unused_code_remover;

TEST(unused_code_remover, calculation_without_a_use) {
    built_function test({.parameters = {bytecode_type::i32}, .results = {bytecode_type::i32}});
    const auto one = test.builder.constants.integer(bytecode_type::i32, 1);
    test.builder.integers.multiply(test.builder.integers.add(test.parameter(0), one), one);
    test.builder.block_ends.return_values({test.parameter(0)});

    expect_optimized(test.program, unused_code_remover::run, R"(

  block 0 (%0: i32):
    return %0
)");
}

TEST(unused_code_remover, load_and_reading_of_a_text_without_a_use) {
    built_function test({.parameters = {bytecode_type::address, bytecode_type::i64}});
    test.set_position();
    test.builder.memory.load(bytecode_type::i32, test.parameter(0));
    test.builder.calls.call_runtime(shade::runtime_function::get_character, {test.parameter(0), test.parameter(1), test.parameter(1)});
    test.builder.block_ends.return_values();

    expect_optimized(test.program, unused_code_remover::run, R"(

  block 0 (%0: address, %1: i64):
    return
)");
}

TEST(unused_code_remover, everything_with_an_effect_stays) {
    built_function test({.parameters = {bytecode_type::address, bytecode_type::i64}});
    test.set_position();
    test.builder.checks.check_null(test.parameter(0));
    test.builder.checks.check_divisor(test.parameter(1));
    test.builder.memory.store(test.parameter(0), test.parameter(1));
    test.builder.memory.clear_memory(test.parameter(0), test.parameter(1));
    test.builder.calls.call_runtime(shade::runtime_function::allocate, {test.parameter(1)});
    test.builder.block_ends.return_values();

    expect_optimized(test.program, unused_code_remover::run, R"(

  block 0 (%0: address, %1: i64):
    check_null %0 at 0:12
    check_divisor i64 %1 at 0:12
    store i64 %0, 0, %1
    clear_memory %0, %1
    %2 = call_runtime allocate, %1 at 0:12
    return
)");
}

//the total and the counter of a loop, of which only the counter decides how long it runs
TEST(unused_code_remover, loop_variable_that_only_needs_itself) {
    built_function test({.parameters = {bytecode_type::i32}});
    auto &builder = test.builder;
    const auto condition = builder.add_block({bytecode_type::i32, bytecode_type::i32});
    const auto body = builder.add_block();
    const auto end = builder.add_block();
    const auto zero = builder.constants.integer(bytecode_type::i32, 0);
    builder.block_ends.jump(condition, {zero, test.parameter(0)});

    builder.set_block(condition);
    const auto total = builder.get_parameter(condition, 0);
    const auto counter = builder.get_parameter(condition, 1);
    builder.block_ends.branch(builder.comparisons.less_signed(zero, counter), {.block = body, .arguments = {}}, {.block = end, .arguments = {}});

    builder.set_block(body);
    const auto new_total = builder.integers.add(total, counter);
    builder.block_ends.jump(condition, {new_total, builder.integers.subtract(counter, builder.constants.integer(bytecode_type::i32, 1))});

    builder.set_block(end);
    builder.block_ends.return_values();

    expect_optimized(test.program, unused_code_remover::run, R"(

  block 0 (%0: i32):
    %1 = constant i32 0
    jump block 1(%0)

  block 1 (%2: i32):
    %3 = less_signed i32 %1, %2
    branch %3, block 2, block 3

  block 2:
    %4 = constant i32 1
    %5 = subtract i32 %2, %4
    jump block 1(%5)

  block 3:
    return
)");
}

//a loop that never ends can be noticed, although it has no effect
TEST(unused_code_remover, loop_without_an_effect_stays) {
    built_function test;
    const auto loop = test.builder.add_block();
    test.builder.block_ends.jump(loop);
    test.builder.set_block(loop);
    test.builder.block_ends.jump(loop);

    expect_optimized(test.program, unused_code_remover::run, R"(

  block 0:
    jump block 1

  block 1:
    jump block 1
)");
}
