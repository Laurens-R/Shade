//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <bit>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>

#include "../executed_program.hpp"

using shade::block_number;
using shade::bytecode_type;
using shade::function_builder;


TEST(block_end_lowering, swaps_parameters_in_a_loop) {
    executed_program program;
    const auto function = program.add_function({.parameters = {bytecode_type::i32}, .results = {bytecode_type::i64, bytecode_type::i64}});
    function_builder builder(program.program, function);
    const auto loop = builder.add_block({bytecode_type::i32, bytecode_type::i64, bytecode_type::i64});
    const auto end = builder.add_block({bytecode_type::i64, bytecode_type::i64});
    builder.block_ends.jump(loop, {builder.get_parameter(block_number{0}, 0), builder.constants.integer(bytecode_type::i64, 1), builder.constants.integer(bytecode_type::i64, 2)});

    builder.set_block(loop);
    const auto count = builder.get_parameter(loop, 0);
    const auto first = builder.get_parameter(loop, 1);
    const auto second = builder.get_parameter(loop, 2);
    const auto next = builder.integers.subtract(count, builder.constants.integer(bytecode_type::i32, 1));
    const auto continues = builder.comparisons.not_equal(count, builder.constants.integer(bytecode_type::i32, 0));
    builder.block_ends.branch(continues, {loop, {next, second, first}}, {end, {first, second}});

    builder.set_block(end);
    builder.block_ends.return_values({builder.get_parameter(end, 0), builder.get_parameter(end, 1)});
    program.generate();

    EXPECT_EQ(program.run({0}), (std::vector<uint64_t>{1, 2}));
    EXPECT_EQ(program.run({3}), (std::vector<uint64_t>{2, 1}));
    EXPECT_EQ(program.run({4}), (std::vector<uint64_t>{1, 2}));
}

TEST(block_end_lowering, exit) {
    executed_program program;
    const auto caller = program.add_function({.parameters = {bytecode_type::i32}});
    const auto leaving = program.add_function({.parameters = {bytecode_type::i32}});
    function_builder caller_builder(program.program, caller);
    (void) caller_builder.calls.call(leaving, {caller_builder.get_parameter(block_number{0}, 0)});
    caller_builder.block_ends.return_values();
    function_builder builder(program.program, leaving);
    builder.block_ends.exit(builder.get_parameter(block_number{0}, 0));
    program.generate();

    for (const int32_t code : std::vector{0, 7, -1}) {
        const shade::execution_result expected{.kind = shade::execution_result_kind::exit, .exit_code = code, .error = {}};
        EXPECT_EQ(program.run_to_end({static_cast<uint32_t>(code)}), expected);
    }
}

TEST(block_end_lowering, both_sides_of_a_branch_use_the_same_constant) {
    executed_program program;
    const auto function = program.add_function({.parameters = {bytecode_type::boolean, bytecode_type::address}, .results = {bytecode_type::i64, bytecode_type::address}});
    function_builder builder(program.program, function);
    const auto first = builder.add_block({bytecode_type::i64, bytecode_type::address});
    const auto second = builder.add_block({bytecode_type::i64, bytecode_type::address});
    const auto constant = builder.constants.integer(bytecode_type::i64, 7);
    const auto field = builder.constants.offset_address(builder.get_parameter(block_number{0}, 1), 16);
    builder.block_ends.branch(builder.get_parameter(block_number{0}, 0), {first, {constant, field}}, {second, {constant, field}});
    builder.set_block(first);
    builder.block_ends.return_values({builder.get_parameter(first, 0), builder.get_parameter(first, 1)});
    builder.set_block(second);
    builder.block_ends.return_values({builder.get_parameter(second, 0), builder.get_parameter(second, 1)});
    program.generate();

    EXPECT_EQ(program.run({1, 100}), (std::vector<uint64_t>{7, 116}));
    EXPECT_EQ(program.run({0, 100}), (std::vector<uint64_t>{7, 116}));
}

TEST(block_end_lowering, blocks_in_another_order_than_they_run) {
    executed_program program;
    const auto function = program.add_function({.parameters = {bytecode_type::i64}, .results = {bytecode_type::i64}});
    function_builder builder(program.program, function);
    const auto parameter = builder.get_parameter(block_number{0}, 0);
    const auto result = builder.constants.slot_address(builder.add_slot(8, 8));
    const auto middle = builder.add_block();
    const auto end = builder.add_block();
    const auto maker = builder.add_block();
    builder.block_ends.jump(maker);
    //the registers that this block does not need anymore cannot contain a value of `maker`, which has run before it
    builder.set_block(middle);
    const auto first = builder.integers.multiply(parameter, parameter);
    const auto second = builder.integers.multiply(first, parameter);
    builder.memory.store(result, builder.integers.multiply(first, second));
    builder.block_ends.jump(end);
    builder.set_block(maker);
    const auto value = builder.integers.multiply(parameter, builder.constants.integer(bytecode_type::i64, 10));
    const auto other_value = builder.integers.multiply(value, builder.constants.integer(bytecode_type::i64, 10));
    builder.block_ends.jump(middle);
    builder.set_block(end);
    builder.block_ends.return_values({builder.integers.add(builder.integers.add(value, other_value), builder.memory.load(bytecode_type::i64, result))});
    program.generate();

    //2^5 + 20 + 200
    EXPECT_EQ(program.run({2}), std::vector<uint64_t>{252});
}

TEST(block_end_lowering, block_without_a_path_before_the_next_one) {
    executed_program program;
    const auto function = program.add_function({.parameters = {bytecode_type::boolean}, .results = {bytecode_type::i32}});
    function_builder builder(program.program, function);
    const auto unreachable = builder.add_block();
    const auto next = builder.add_block();
    const auto last = builder.add_block({bytecode_type::i32});
    const auto constant = [&](const uint64_t value) { return builder.constants.integer(bytecode_type::i32, value); };
    builder.block_ends.branch(builder.get_parameter(block_number{0}, 0), {last, {constant(1)}}, {next, {}});
    builder.set_block(unreachable);
    builder.block_ends.jump(last, {constant(2)});
    builder.set_block(next);
    builder.block_ends.jump(last, {constant(3)});
    builder.set_block(last);
    builder.block_ends.return_values({builder.get_parameter(last, 0)});
    program.generate();

    EXPECT_EQ(program.run({1}), std::vector<uint64_t>{1});
    EXPECT_EQ(program.run({0}), std::vector<uint64_t>{3});
}

TEST(block_end_lowering, branch_with_a_comparison) {
    const double not_a_number = std::numeric_limits<double>::quiet_NaN();
    const std::vector<std::pair<double, double>> numbers = {{1, 2}, {2, 1}, {1, 1}, {1, not_a_number}, {not_a_number, 1}, {not_a_number, not_a_number}};

    //with and without another use of the result, and with arguments for both sides
    for (const bool is_used_twice : {false, true}) {
        for (size_t kind = 0; kind < 4; ++kind) {
            executed_program program;
            const auto function = program.add_function({.parameters = {bytecode_type::f64, bytecode_type::f64}, .results = {bytecode_type::i32, bytecode_type::boolean}});
            function_builder builder(program.program, function);
            const auto left = builder.get_parameter(block_number{0}, 0);
            const auto right = builder.get_parameter(block_number{0}, 1);
            const auto if_true = builder.add_block({bytecode_type::i32});
            const auto if_false = builder.add_block({bytecode_type::i32});
            const auto one = builder.constants.integer(bytecode_type::i32, 1);
            const auto two = builder.constants.integer(bytecode_type::i32, 2);
            const auto no_result = builder.constants.boolean(false);
            const auto compare = [&] {
                switch (kind) {
                    case 0: return builder.comparisons.float_equal(left, right);
                    case 1: return builder.comparisons.float_not_equal(left, right);
                    case 2: return builder.comparisons.float_less(left, right);
                    default: return builder.comparisons.float_less_equal(left, right);
                }
            };
            const auto condition = compare();
            builder.block_ends.branch(condition, {if_true, {one}}, {if_false, {two}});

            for (const auto block : {if_true, if_false}) {
                builder.set_block(block);
                builder.block_ends.return_values({builder.get_parameter(block, 0), is_used_twice ? condition : no_result});
            }

            program.generate();

            for (const auto &[first, second] : numbers) {
                const bool results[] = {first == second, first != second, first < second, first <= second};
                const bool expected = results[kind];

                EXPECT_EQ(program.run({std::bit_cast<uint64_t>(first), std::bit_cast<uint64_t>(second)}), (std::vector<uint64_t>{expected ? 1u : 2u, is_used_twice && expected ? 1u : 0u})) << kind << ": " << first << " and " << second;
            }
        }
    }
}

TEST(block_end_lowering, branch_with_a_constant_in_the_comparison) {
    executed_program program;
    const auto function = program.add_function({.parameters = {bytecode_type::i8}, .results = {bytecode_type::i32}});
    function_builder builder(program.program, function);
    const auto if_true = builder.add_block();
    const auto if_false = builder.add_block();
    const auto condition = builder.comparisons.less_signed(builder.get_parameter(block_number{0}, 0), builder.constants.integer(bytecode_type::i8, static_cast<uint8_t>(-3)));
    builder.block_ends.branch(condition, {if_true, {}}, {if_false, {}});
    builder.set_block(if_true);
    builder.block_ends.return_values({builder.constants.integer(bytecode_type::i32, 1)});
    builder.set_block(if_false);
    builder.block_ends.return_values({builder.constants.integer(bytecode_type::i32, 2)});
    program.generate();

    EXPECT_EQ(program.run({static_cast<uint8_t>(-4)}), std::vector<uint64_t>{1});
    EXPECT_EQ(program.run({static_cast<uint8_t>(-3)}), std::vector<uint64_t>{2});
    EXPECT_EQ(program.run({5}), std::vector<uint64_t>{2});
}

TEST(block_end_lowering, comparison_that_an_earlier_block_uses) {
    executed_program program;
    const auto function = program.add_function({.parameters = {bytecode_type::i64}, .results = {bytecode_type::boolean}});
    function_builder builder(program.program, function);
    const auto user = builder.add_block();
    const auto maker = builder.add_block();
    const auto end = builder.add_block();
    builder.block_ends.jump(maker);
    builder.set_block(maker);
    const auto condition = builder.comparisons.less_signed(builder.get_parameter(block_number{0}, 0), builder.constants.integer(bytecode_type::i64, 10));
    builder.block_ends.branch(condition, {user, {}}, {end, {}});
    //this one is placed first, so its use has already been lowered
    builder.set_block(user);
    builder.block_ends.return_values({condition});
    builder.set_block(end);
    builder.block_ends.return_values({builder.constants.boolean(false)});
    program.generate();

    EXPECT_EQ(program.run({5}), std::vector<uint64_t>{1});
    EXPECT_EQ(program.run({15}), std::vector<uint64_t>{0});
}

TEST(block_end_lowering, return_the_same_value_twice) {
    executed_program program;
    const auto function = program.add_function({.parameters = {bytecode_type::i64}, .results = {bytecode_type::i64, bytecode_type::i64}});
    function_builder builder(program.program, function);
    const auto parameter = builder.get_parameter(block_number{0}, 0);
    builder.block_ends.return_values({parameter, parameter});
    program.generate();

    EXPECT_EQ(program.run({7}), (std::vector<uint64_t>{7, 7}));
}
