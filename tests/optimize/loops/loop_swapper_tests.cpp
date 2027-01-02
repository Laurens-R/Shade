//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include <cstddef>
#include <cstdint>
#include <functional>
#include <limits>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/function_rewriter.hpp>
#include <compiler/frontend/optimize/loops/loop_swapper.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <tests/bytecode/built_function.hpp>
#include <tests/optimize/loops/built_loop.hpp>
#include <tests/optimize/optimized_function.hpp>

using shade::bytecode_type;
using shade::register_number;

namespace {
    bool swap(shade::bytecode_function &function) {
        const shade::loop_structure loops(function, std::numeric_limits<size_t>::max());
        const shade::counted_loops counted(function, loops);
        const bool is_changed = shade::loop_swapper::run(function, loops, counted);
        shade::function_rewriter::renumber(function);

        return is_changed;
    }

    /// Two loops over a grid, with a sum in both of them. The default is that of the example in the design, which is swapped.
    struct built_nest {
        uint64_t row_count = 64;
        uint64_t column_count = 32;
        /// Gives the value that is added to the sum in each round.
        std::function<register_number(built_function &, register_number x, register_number y)> add_round;
        bytecode_type sum_type = bytecode_type::i64;
        /// Adds code to the outer loop, before the inner one.
        std::function<void(built_function &, register_number x)> add_outer_code = nullptr;
        bool returns_counter = false;
        bool starts_with_outer_counter = false;
    };

    register_number add_element(built_function &test, const register_number address, const register_number x, const register_number y) {
        return test.builder.constants.element_address(test.builder.constants.element_address(address, y, 256), x, 8);
    }

    /// The function gets two addresses, and has two slots with room for the grid.
    void build(built_function &test, const built_nest &nest) {
        auto &builder = test.builder;
        auto &constants = builder.constants;
        test.set_position();
        const auto zero = constants.integer(bytecode_type::i64, 0);
        const auto first_sum = nest.sum_type == bytecode_type::i64 ? zero : constants.floating_point(nest.sum_type, 0.0);
        const auto row_count = constants.integer(bytecode_type::i64, nest.row_count);
        const auto column_count = constants.integer(bytecode_type::i64, nest.column_count);
        const auto outer = builder.add_block({bytecode_type::i64, nest.sum_type});
        const auto outer_body = builder.add_block();
        const auto inner = builder.add_block({bytecode_type::i64, nest.sum_type});
        const auto inner_body = builder.add_block();
        const auto inner_end = builder.add_block();
        const auto end = builder.add_block();
        const auto x = builder.get_parameter(outer, 0);
        const auto y = builder.get_parameter(inner, 0);
        const auto sum = builder.get_parameter(inner, 1);

        builder.block_ends.jump(outer, {zero, first_sum});
        builder.set_block(outer);
        builder.block_ends.branch(builder.comparisons.less_signed(x, column_count), {outer_body}, {end});
        builder.set_block(outer_body);

        if (nest.add_outer_code) {
            nest.add_outer_code(test, x);
        }

        builder.block_ends.jump(inner, {nest.starts_with_outer_counter ? x : zero, builder.get_parameter(outer, 1)});
        builder.set_block(inner);
        builder.block_ends.branch(builder.comparisons.less_signed(y, row_count), {inner_body}, {inner_end});
        builder.set_block(inner_body);
        const auto value = nest.add_round(test, x, y);
        const auto next_sum = nest.sum_type == bytecode_type::i64 ? builder.integers.add(sum, value) : builder.floats.add(sum, value);
        builder.block_ends.jump(inner, {builder.integers.add(y, constants.integer(bytecode_type::i64, 1)), next_sum});
        builder.set_block(inner_end);
        builder.block_ends.jump(outer, {builder.integers.add(x, constants.integer(bytecode_type::i64, 1)), sum});
        builder.set_block(end);
        const auto result = builder.get_parameter(outer, 1);
        builder.block_ends.return_values({nest.returns_counter ? x : nest.sum_type == bytecode_type::i64 ? result : zero});
        ASSERT_EQ(test.find_error(), "");
    }

    bool is_swapped(const built_nest &nest) {
        built_function test({.parameters = {bytecode_type::address, bytecode_type::address}, .results = {bytecode_type::i64}});
        test.builder.add_slot(64 * 256, 8);
        test.builder.add_slot(64 * 256, 8);
        build(test, nest);
        const bool is_changed = swap(test.function());
        EXPECT_EQ(test.find_error(), "");

        return is_changed;
    }

    register_number load_element(built_function &test, const register_number x, const register_number y) {
        return test.builder.memory.load(bytecode_type::i64, add_element(test, test.parameter(0), x, y));
    }

    register_number get_slot(built_function &test, const uint32_t slot) {
        return test.builder.constants.slot_address(shade::slot_number{slot});
    }
}

TEST(loop_swapper, example_of_the_design) {
    built_function test({.parameters = {bytecode_type::address}, .results = {bytecode_type::i64}});
    build(test, {.add_round = load_element});

    expect_optimized(test.program, [](shade::bytecode_function &function) { EXPECT_TRUE(swap(function)); }, R"(

  block 0 (%0: address):
    %1 = constant i64 0
    %2 = constant i64 64
    %3 = constant i64 32
    %4 = constant i64 1
    %5 = constant i64 1
    jump block 1(%1, %1)

  block 1 (%6: i64, %7: i64):
    %8 = less_signed i64 %6, %2
    branch %8, block 2, block 6

  block 2:
    jump block 3(%1, %7)

  block 3 (%9: i64, %10: i64):
    %11 = less_signed i64 %9, %3
    branch %11, block 4, block 5

  block 4:
    %12 = less_signed i64 %9, %3
    %13 = add i64 %9, %4
    %14 = element_address %0, %6, 256
    %15 = element_address %14, %9, 8
    %16 = load i64 %15, 0
    %17 = add i64 %10, %16
    %18 = add i64 %6, %5
    %19 = constant i64 1
    %20 = add i64 %9, %19
    jump block 3(%20, %17)

  block 5:
    %21 = constant i64 1
    %22 = add i64 %6, %21
    jump block 1(%22, %10)

  block 6:
    return %7
)");
}

TEST(loop_swapper, loops_in_the_right_order) {
    EXPECT_TRUE(is_swapped({.add_round = load_element}));
    EXPECT_FALSE(is_swapped({.add_round = [](built_function &test, const register_number x, const register_number y) { return load_element(test, y, x); }}));
    //no memory at all
    EXPECT_FALSE(is_swapped({.add_round = [](built_function &test, const register_number x, const register_number y) { return test.builder.integers.multiply(x, y); }}));
    //one of the two would take larger steps
    EXPECT_FALSE(is_swapped({.add_round = [](built_function &test, const register_number x, const register_number y) { return test.builder.integers.add(load_element(test, x, y), load_element(test, y, x)); }}));
}

TEST(loop_swapper, sums) {
    //the order matters for a number with a fraction
    EXPECT_FALSE(is_swapped({.add_round = [](built_function &test, const register_number x, const register_number y) { return test.builder.memory.load(bytecode_type::f64, add_element(test, test.parameter(0), x, y)); }, .sum_type = bytecode_type::f64}));
    //the value of the sum is used in the round
    EXPECT_FALSE(is_swapped({.add_round = [](built_function &test, const register_number x, const register_number y) { return test.builder.integers.multiply(load_element(test, x, y), test.builder.get_parameter(shade::block_number{3}, 1)); }}));
}

TEST(loop_swapper, counters_and_limits) {
    EXPECT_FALSE(is_swapped({.add_round = load_element, .returns_counter = true}));
    EXPECT_FALSE(is_swapped({.add_round = load_element, .starts_with_outer_counter = true}));
}

TEST(loop_swapper, code_in_the_outer_loop) {
    EXPECT_TRUE(is_swapped({.add_round = load_element, .add_outer_code = [](built_function &test, const register_number x) { test.builder.integers.multiply(x, x); }}));
    EXPECT_FALSE(is_swapped({.add_round = load_element, .add_outer_code = [](built_function &test, const register_number x) { test.builder.memory.store(test.parameter(1), x); }}));
    EXPECT_FALSE(is_swapped({.add_round = load_element, .add_outer_code = [](built_function &test, register_number) { test.builder.checks.check_null(test.parameter(1)); }}));
}

TEST(loop_swapper, checks_and_calls) {
    EXPECT_FALSE(is_swapped({.add_round = [](built_function &test, const register_number x, const register_number y) {
        test.builder.checks.check_bounds(x, y);
        return load_element(test, x, y);
    }}));
    EXPECT_FALSE(is_swapped({.add_round = [](built_function &test, const register_number x, const register_number y) {
        test.builder.calls.call(shade::function_number{0}, {test.parameter(0), test.parameter(1)});
        return load_element(test, x, y);
    }}));
}

TEST(loop_swapper, writes) {
    const auto store_in = [](const std::function<register_number(built_function &)> &get_target, const std::function<register_number(built_function &)> &get_source, const uint64_t distance) {
        return [=](built_function &test, const register_number x, const register_number y) {
            const auto value = test.builder.memory.load(bytecode_type::i64, add_element(test, get_source(test), x, y));
            test.builder.memory.store(test.builder.constants.offset_address(add_element(test, get_target(test), x, y), distance), value);

            return value;
        };
    };
    const auto first_slot = [](built_function &test) { return get_slot(test, 0); };
    const auto second_slot = [](built_function &test) { return get_slot(test, 1); };
    const auto first_parameter = [](const built_function &test) { return test.parameter(0); };
    const auto second_parameter = [](const built_function &test) { return test.parameter(1); };

    EXPECT_TRUE(is_swapped({.add_round = store_in(first_slot, second_slot, 0)}));
    //both can be the same memory
    EXPECT_FALSE(is_swapped({.add_round = store_in(first_parameter, second_parameter, 0)}));
    EXPECT_FALSE(is_swapped({.add_round = store_in(first_slot, first_slot, 8)}));
    //the rows would overlap, so that a later round writes the same element
    EXPECT_FALSE(is_swapped({.column_count = 33, .add_round = store_in(first_slot, second_slot, 0)}));
}

TEST(loop_swapper, element_that_is_read_and_written) {
    EXPECT_TRUE(is_swapped({.add_round = [](built_function &test, const register_number x, const register_number y) {
        const auto address = add_element(test, test.parameter(0), x, y);
        const auto value = test.builder.integers.add(test.builder.memory.load(bytecode_type::i64, address), x);
        test.builder.memory.store(address, value);

        return value;
    }}));
}
