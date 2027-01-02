//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include <algorithm>
#include <cstddef>
#include <functional>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/loops/calculation_mover.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/opcode.hpp>
#include <shared/limits.hpp>
#include <tests/bytecode/built_function.hpp>
#include <tests/optimize/loops/built_loop.hpp>
#include <tests/optimize/optimized_function.hpp>

using shade::bytecode_type;
using shade::opcode;
using shade::register_number;

namespace {
    void move_calculations(shade::bytecode_function &function) {
        change_loops(function, [](shade::bytecode_function &changed_function, shade::loop_structure &loops, const shade::counted_loops &) { shade::calculation_mover::run(changed_function, loops); });
    }

    /// How many instructions of this kind are in the round of a loop after the move. The function gets an `address`, two `i64` and an `f64`.
    size_t count_left(const opcode operation, const std::function<void(built_function &, register_number)> &add_code) {
        built_function test({.parameters = {bytecode_type::address, bytecode_type::i64, bytecode_type::i64, bytecode_type::f64}});
        test.set_position();
        add_loop(test.builder, {.start = test.parameter(1), .limit = test.parameter(2)}, [&](const register_number counter) { add_code(test, counter); });
        test.builder.block_ends.return_values();
        EXPECT_EQ(test.find_error(), "");
        move_calculations(test.function());
        EXPECT_EQ(test.find_error(), "");

        return static_cast<size_t>(std::ranges::count(test.function().blocks[2].instructions, operation, &shade::instruction::operation));
    }
}

TEST(calculation_mover, calculation_and_what_it_needs) {
    built_function test({.parameters = {bytecode_type::address, bytecode_type::i64, bytecode_type::f64}});
    auto &builder = test.builder;
    add_loop(builder, {.start = test.parameter(1), .limit = test.parameter(1)}, [&](const register_number counter) {
        const auto half = builder.floats.multiply(test.parameter(2), builder.constants.floating_point(bytecode_type::f64, 0.5));
        const auto place = builder.integers.multiply(test.parameter(1), builder.constants.integer(bytecode_type::i64, 3));
        builder.memory.store(builder.constants.element_address(builder.constants.offset_address(test.parameter(0), 16), counter, 8), half);
        builder.memory.store(builder.constants.element_address(builder.constants.offset_address(test.parameter(0), 32), place, 8), half);
    });
    builder.block_ends.return_values();

    //an offset without a use before the loop stays, because the backend puts it in the instruction that needs it
    expect_optimized(test.program, move_calculations, R"(

  block 0 (%0: address, %1: i64, %2: f64):
    %3 = constant f64 0.5
    %4 = float_multiply f64 %2, %3
    %5 = constant i64 3
    %6 = multiply i64 %1, %5
    %7 = offset_address %0, 32
    %8 = element_address %7, %6, 8
    jump block 1(%1)

  block 1 (%9: i64):
    %10 = less_signed i64 %9, %1
    branch %10, block 2, block 3

  block 2:
    %11 = offset_address %0, 16
    %12 = element_address %11, %9, 8
    store f64 %12, 0, %4
    store f64 %8, 0, %4
    %13 = constant i64 1
    %14 = add i64 %9, %13
    jump block 1(%14)

  block 3:
    return
)");
}

TEST(calculation_mover, calculation_with_the_counter_stays) {
    EXPECT_EQ(count_left(opcode::multiply, [](built_function &test, const register_number counter) { test.builder.integers.multiply(counter, test.parameter(1)); }), 1);
    EXPECT_EQ(count_left(opcode::multiply, [](built_function &test, register_number) { test.builder.integers.multiply(test.parameter(2), test.parameter(1)); }), 0);
}

TEST(calculation_mover, division) {
    const auto divide_by = [](const std::function<register_number(built_function &)> &get_divisor) {
        return [=](built_function &test, register_number) { test.builder.integers.divide_signed(test.parameter(1), get_divisor(test)); };
    };
    EXPECT_EQ(count_left(opcode::divide_signed, divide_by([](built_function &test) { return test.builder.constants.integer(bytecode_type::i64, 7); })), 0);
    EXPECT_EQ(count_left(opcode::divide_signed, divide_by([](built_function &test) { return test.builder.constants.integer(bytecode_type::i64, 0); })), 1);
    EXPECT_EQ(count_left(opcode::divide_signed, divide_by([](built_function &test) { return test.parameter(2); })), 1);
    //without an error, whatever the divisor is
    EXPECT_EQ(count_left(opcode::float_divide, [](built_function &test, register_number) { test.builder.floats.divide(test.parameter(3), test.parameter(3)); }), 0);
}

TEST(calculation_mover, memory_and_checks_stay) {
    EXPECT_EQ(count_left(opcode::load, [](built_function &test, register_number) { test.builder.memory.load(bytecode_type::i64, test.parameter(0)); }), 1);
    EXPECT_EQ(count_left(opcode::check_null, [](built_function &test, register_number) { test.builder.checks.check_null(test.parameter(0)); }), 1);
}

TEST(calculation_mover, comparison_directly_before_its_use_stays) {
    EXPECT_EQ(count_left(opcode::less_signed, [](built_function &test, const register_number counter) {
        const auto condition = test.builder.comparisons.less_signed(test.parameter(1), test.parameter(2));
        test.builder.comparisons.select(condition, counter, test.parameter(1));
    }), 1);
    EXPECT_EQ(count_left(opcode::less_signed, [](built_function &test, register_number) { test.builder.comparisons.less_signed(test.parameter(1), test.parameter(2)); }), 0);
}

TEST(calculation_mover, loop_with_a_call_stays) {
    EXPECT_EQ(count_left(opcode::multiply, [](built_function &test, register_number) {
        test.builder.integers.multiply(test.parameter(1), test.parameter(2));
        test.builder.calls.call(shade::function_number{0}, {test.parameter(0), test.parameter(1), test.parameter(2), test.parameter(3)});
    }), 1);
}

TEST(calculation_mover, number_of_calculations) {
    for (const size_t additional_count : {0, 1, 3}) {
        EXPECT_EQ(count_left(opcode::multiply, [&](built_function &test, register_number) {
            auto value = test.parameter(1);

            for (size_t count = 0; count < shade::limits::maximum_moved_calculations + additional_count; ++count) {
                value = test.builder.integers.multiply(value, test.parameter(2));
            }
        }), additional_count);
    }
}

TEST(calculation_mover, out_of_as_many_loops_as_possible) {
    built_function test({.parameters = {bytecode_type::i64, bytecode_type::i64}});
    auto &builder = test.builder;
    const loop_header header = {.start = test.parameter(0), .limit = test.parameter(1)};
    add_loop(builder, header, [&](const register_number outer) {
        add_loop(builder, header, [&](const register_number inner) {
            const auto first = builder.integers.multiply(test.parameter(0), test.parameter(1));
            const auto second = builder.integers.subtract(first, outer);
            builder.integers.bitwise_xor(second, inner);
        });
    });
    builder.block_ends.return_values();
    move_calculations(test.function());
    EXPECT_EQ(test.find_error(), "");

    const auto is_in_block = [&](const size_t block, const opcode operation) { return std::ranges::contains(test.function().blocks[block].instructions, operation, &shade::instruction::operation); };
    EXPECT_TRUE(is_in_block(0, opcode::multiply));
    EXPECT_TRUE(is_in_block(2, opcode::subtract));
    EXPECT_TRUE(is_in_block(5, opcode::bitwise_xor));
}
