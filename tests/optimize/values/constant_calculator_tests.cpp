//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <array>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <span>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/values/constant_calculator.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/bytecode/opcode.hpp>
#include <tests/backend/executed_program.hpp>
#include <tests/optimize/values/simplified_value.hpp>

using shade::bytecode_type;
using shade::constant_calculator;
using shade::function_builder;
using shade::opcode;
using shade::register_number;

namespace {
    using binary_method = std::vector<register_number (*)(function_builder &, register_number, register_number)>;

    const binary_method integer_instructions = {
        [](function_builder &builder, const register_number left, const register_number right) { return builder.integers.add(left, right); },
        [](function_builder &builder, const register_number left, const register_number right) { return builder.integers.subtract(left, right); },
        [](function_builder &builder, const register_number left, const register_number right) { return builder.integers.multiply(left, right); },
        [](function_builder &builder, const register_number left, const register_number) { return builder.integers.negate(left); },
        [](function_builder &builder, const register_number left, const register_number right) { return builder.integers.divide_signed(left, right); },
        [](function_builder &builder, const register_number left, const register_number right) { return builder.integers.divide_unsigned(left, right); },
        [](function_builder &builder, const register_number left, const register_number right) { return builder.integers.remainder_signed(left, right); },
        [](function_builder &builder, const register_number left, const register_number right) { return builder.integers.remainder_unsigned(left, right); },
        [](function_builder &builder, const register_number left, const register_number right) { return builder.integers.bitwise_and(left, right); },
        [](function_builder &builder, const register_number left, const register_number right) { return builder.integers.bitwise_or(left, right); },
        [](function_builder &builder, const register_number left, const register_number right) { return builder.integers.bitwise_xor(left, right); },
        [](function_builder &builder, const register_number left, const register_number) { return builder.integers.bitwise_not(left); },
        [](function_builder &builder, const register_number left, const register_number right) { return builder.integers.shift_left(left, right); },
        [](function_builder &builder, const register_number left, const register_number right) { return builder.integers.shift_right_signed(left, right); },
        [](function_builder &builder, const register_number left, const register_number right) { return builder.integers.shift_right_unsigned(left, right); },
        [](function_builder &builder, const register_number left, const register_number right) { return builder.comparisons.equal(left, right); },
        [](function_builder &builder, const register_number left, const register_number right) { return builder.comparisons.not_equal(left, right); },
        [](function_builder &builder, const register_number left, const register_number right) { return builder.comparisons.less_signed(left, right); },
        [](function_builder &builder, const register_number left, const register_number right) { return builder.comparisons.less_equal_signed(left, right); },
        [](function_builder &builder, const register_number left, const register_number right) { return builder.comparisons.less_unsigned(left, right); },
        [](function_builder &builder, const register_number left, const register_number right) { return builder.comparisons.less_equal_unsigned(left, right); },
        [](function_builder &builder, const register_number left, const register_number) { return builder.conversions.signed_to_float(left, bytecode_type::f32); },
        [](function_builder &builder, const register_number left, const register_number) { return builder.conversions.signed_to_float(left, bytecode_type::f64); },
        [](function_builder &builder, const register_number left, const register_number) { return builder.conversions.unsigned_to_float(left, bytecode_type::f32); },
        [](function_builder &builder, const register_number left, const register_number) { return builder.conversions.unsigned_to_float(left, bytecode_type::f64); }
    };

    const binary_method float_instructions = {
        [](function_builder &builder, const register_number left, const register_number right) { return builder.floats.add(left, right); },
        [](function_builder &builder, const register_number left, const register_number right) { return builder.floats.subtract(left, right); },
        [](function_builder &builder, const register_number left, const register_number right) { return builder.floats.multiply(left, right); },
        [](function_builder &builder, const register_number left, const register_number right) { return builder.floats.divide(left, right); },
        [](function_builder &builder, const register_number left, const register_number right) { return builder.floats.remainder(left, right); },
        [](function_builder &builder, const register_number left, const register_number) { return builder.floats.negate(left); },
        [](function_builder &builder, const register_number left, const register_number right) { return builder.comparisons.float_equal(left, right); },
        [](function_builder &builder, const register_number left, const register_number right) { return builder.comparisons.float_not_equal(left, right); },
        [](function_builder &builder, const register_number left, const register_number right) { return builder.comparisons.float_less(left, right); },
        [](function_builder &builder, const register_number left, const register_number right) { return builder.comparisons.float_less_equal(left, right); }
    };

    /// Runs each combination of two values as machine code, and compares the result with that of the calculator. It may only refuse a division of an integer by 0, and a result that is NaN.
    void expect_same_as_machine_code(const bytecode_type type, const std::span<const uint64_t> values, const binary_method &methods) {
        for (const auto method : methods) {
            executed_program program;
            const auto function = program.add_function({.parameters = {type, type}, .results = {bytecode_type::i64}});
            function_builder builder(program.program, function);
            const auto result = method(builder, builder.get_parameter(shade::block_number{0}, 0), builder.get_parameter(shade::block_number{0}, 1));
            const auto instruction = program.program.functions[0].blocks[0].instructions.back();
            const auto result_type = builder.get_type(result);
            program.program.functions[0].signature.results = {result_type};
            builder.block_ends.return_values({result});
            program.generate();

            for (const uint64_t left : values) {
                for (const uint64_t right : values) {
                    SCOPED_TRACE(testing::Message() << "operation " << static_cast<int>(instruction.operation) << ", " << left << " and " << right);
                    const bool is_division = instruction.operation >= opcode::divide_signed && instruction.operation <= opcode::remainder_unsigned;
                    const auto calculated = constant_calculator::calculate(instruction, std::array{left, right}, type);

                    if (is_division && right == 0) {
                        EXPECT_FALSE(calculated.has_value());
                        continue;
                    }

                    const uint64_t expected = program.run({left, right})[0];

                    if ((result_type == bytecode_type::f32 && std::isnan(std::bit_cast<float>(static_cast<uint32_t>(expected)))) || (result_type == bytecode_type::f64 && std::isnan(std::bit_cast<double>(expected)))) {
                        EXPECT_FALSE(calculated.has_value());
                    } else {
                        EXPECT_EQ(calculated, expected);
                    }
                }
            }
        }
    }
}

TEST(constant_calculator, integers_are_the_same_as_in_machine_code) {
    for (const auto type : {bytecode_type::i8, bytecode_type::i16, bytecode_type::i32, bytecode_type::i64}) {
        const size_t bit_count = shade::get_size(type) * 8;
        const uint64_t largest = std::numeric_limits<uint64_t>::max() >> (64 - bit_count);
        const uint64_t smallest_signed = uint64_t{1} << (bit_count - 1);

        expect_same_as_machine_code(type, std::array{uint64_t{0}, uint64_t{1}, uint64_t{2}, uint64_t{7}, uint64_t{bit_count - 1}, uint64_t{bit_count}, uint64_t{100}, smallest_signed - 1, smallest_signed, smallest_signed + 1, largest - 6, largest}, integer_instructions);
    }
}

TEST(constant_calculator, extensions_and_truncations_are_the_same_as_in_machine_code) {
    constexpr std::array types = {bytecode_type::i8, bytecode_type::i16, bytecode_type::i32, bytecode_type::i64};

    for (const auto from : types) {
        for (const auto to : types) {
            if (from == to) {
                continue;
            }

            for (const auto operation : {opcode::extend_signed, opcode::extend_unsigned, opcode::truncate}) {
                if ((operation == opcode::truncate) != (from > to)) {
                    continue;
                }

                executed_program program;
                const auto function = program.add_function({.parameters = {from}, .results = {to}});
                function_builder builder(program.program, function);
                const auto value = builder.get_parameter(shade::block_number{0}, 0);
                const auto result = operation == opcode::truncate ? builder.conversions.truncate(value, to) : operation == opcode::extend_signed ? builder.conversions.extend_signed(value, to) : builder.conversions.extend_unsigned(value, to);
                const auto instruction = program.program.functions[0].blocks[0].instructions.back();
                builder.block_ends.return_values({result});
                program.generate();

                const uint64_t largest = std::numeric_limits<uint64_t>::max() >> (64 - shade::get_size(from) * 8);

                for (const uint64_t bits : {uint64_t{0}, uint64_t{5}, largest / 2, largest / 2 + 1, largest}) {
                    EXPECT_EQ(constant_calculator::calculate(instruction, std::array{bits}, from), program.run({bits})[0]) << static_cast<int>(operation) << " of " << bits;
                }
            }
        }
    }
}

TEST(constant_calculator, floating_point_is_the_same_as_in_machine_code) {
    constexpr std::array numbers = {0.0, -0.0, 0.1, 0.5, -0.5, 1.5, 2.5, -2.5, 3.0, 127.5, 255.5, -128.5, 1e10, -1e10, 9.3e18, 1.9e19, 1e-320, std::numeric_limits<double>::max(), std::numeric_limits<double>::infinity(), -std::numeric_limits<double>::infinity(), std::numeric_limits<double>::quiet_NaN()};
    std::vector<uint64_t> f32_bits;
    std::vector<uint64_t> f64_bits;

    for (const double number : numbers) {
        f64_bits.push_back(std::bit_cast<uint64_t>(number));
        f32_bits.push_back(std::bit_cast<uint32_t>(static_cast<float>(number)));
    }

    expect_same_as_machine_code(bytecode_type::f32, f32_bits, float_instructions);
    expect_same_as_machine_code(bytecode_type::f64, f64_bits, float_instructions);
    expect_same_as_machine_code(bytecode_type::f32, f32_bits, {[](function_builder &builder, const register_number left, const register_number) { return builder.conversions.float_extend(left); }});
    expect_same_as_machine_code(bytecode_type::f64, f64_bits, {[](function_builder &builder, const register_number left, const register_number) { return builder.conversions.float_truncate(left); }});

    const binary_method conversions = {
        [](function_builder &builder, const register_number left, const register_number) { return builder.conversions.float_to_signed(left, bytecode_type::i8); },
        [](function_builder &builder, const register_number left, const register_number) { return builder.conversions.float_to_signed(left, bytecode_type::i16); },
        [](function_builder &builder, const register_number left, const register_number) { return builder.conversions.float_to_signed(left, bytecode_type::i32); },
        [](function_builder &builder, const register_number left, const register_number) { return builder.conversions.float_to_signed(left, bytecode_type::i64); },
        [](function_builder &builder, const register_number left, const register_number) { return builder.conversions.float_to_unsigned(left, bytecode_type::i8); },
        [](function_builder &builder, const register_number left, const register_number) { return builder.conversions.float_to_unsigned(left, bytecode_type::i16); },
        [](function_builder &builder, const register_number left, const register_number) { return builder.conversions.float_to_unsigned(left, bytecode_type::i32); },
        [](function_builder &builder, const register_number left, const register_number) { return builder.conversions.float_to_unsigned(left, bytecode_type::i64); }
    };

    expect_same_as_machine_code(bytecode_type::f32, f32_bits, conversions);
    expect_same_as_machine_code(bytecode_type::f64, f64_bits, conversions);
}

TEST(constant_calculator, result_becomes_a_constant) {
    EXPECT_EQ(simplify_value(bytecode_type::i32, bytecode_type::boolean, [](built_function &test) {
        const auto sum = test.builder.integers.add(test.builder.constants.integer(bytecode_type::i32, 2), test.builder.constants.integer(bytecode_type::i32, 3));

        return test.builder.comparisons.logical_not(test.builder.comparisons.equal(sum, test.builder.constants.integer(bytecode_type::i32, 5)));
    }), "%2 = constant bool false\nreturn %2\n");
}

TEST(constant_calculator, division_by_zero_stays) {
    EXPECT_EQ(simplify_value(bytecode_type::i32, bytecode_type::i32, [](built_function &test) {
        const auto zero = test.builder.constants.integer(bytecode_type::i32, 0);
        test.builder.checks.check_divisor(zero);

        return test.builder.integers.divide_signed(test.builder.constants.integer(bytecode_type::i32, 3), zero);
    }), "%2 = constant i32 0\ncheck_divisor i32 %2 at 0:12\n%3 = constant i32 3\n%4 = divide_signed i32 %3, %2\nreturn %4\n");
}
