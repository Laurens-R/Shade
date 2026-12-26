//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <bit>
#include <cstdint>
#include <functional>
#include <limits>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>

#include "../executed_program.hpp"

using shade::block_number;
using shade::bytecode_type;
using shade::function_builder;
using shade::register_number;

namespace {
    using registers = std::vector<register_number>;

    /// Runs the instructions with the parameters of a function, and gives the results that they return.
    std::vector<uint64_t> run(const std::vector<bytecode_type> &types, const std::vector<bytecode_type> &result_types, const std::vector<uint64_t> &arguments, const std::function<registers(function_builder &, const registers &)> &add_instructions) {
        executed_program program;
        const auto function = program.add_function({.parameters = types, .results = result_types});
        function_builder builder(program.program, function);
        registers parameters;

        for (size_t index = 0; index < types.size(); ++index) {
            parameters.push_back(builder.get_parameter(block_number{0}, index));
        }

        builder.block_ends.return_values(add_instructions(builder, parameters));
        program.generate();

        return program.run(arguments);
    }
}

TEST(select_lowering, comparison_directly_before_it) {
    const auto add_largest = [](function_builder &builder, const registers &values) {
        return registers{builder.comparisons.select(builder.comparisons.less_signed(values[1], values[0]), values[0], values[1])};
    };

    EXPECT_EQ(run({bytecode_type::i64, bytecode_type::i64}, {bytecode_type::i64}, {3, 9}, add_largest), std::vector<uint64_t>{9});
    EXPECT_EQ(run({bytecode_type::i64, bytecode_type::i64}, {bytecode_type::i64}, {9, 3}, add_largest), std::vector<uint64_t>{9});
}

TEST(select_lowering, comparison_of_floating_point_numbers) {
    const auto add_largest = [](function_builder &builder, const registers &values) {
        return registers{builder.comparisons.select(builder.comparisons.float_less(values[1], values[0]), values[0], values[1])};
    };
    const auto one = std::bit_cast<uint64_t>(1.0);
    const auto infinity = std::bit_cast<uint64_t>(std::numeric_limits<double>::infinity());

    EXPECT_EQ(run({bytecode_type::f64, bytecode_type::f64}, {bytecode_type::f64}, {infinity, one}, add_largest), std::vector{infinity});
    EXPECT_EQ(run({bytecode_type::f64, bytecode_type::f64}, {bytecode_type::f64}, {one, infinity}, add_largest), std::vector{infinity});
}

//the second operand and the values need no register of their own before the `select`
TEST(select_lowering, constants) {
    const auto add_selection = [](function_builder &builder, const registers &values) {
        const auto limit = builder.constants.integer(bytecode_type::i32, 100);
        const auto zero = builder.constants.integer(bytecode_type::i32, 0);

        return registers{builder.comparisons.select(builder.comparisons.less_unsigned(values[0], limit), zero, limit)};
    };

    EXPECT_EQ(run({bytecode_type::i32}, {bytecode_type::i32}, {99}, add_selection), std::vector<uint64_t>{0});
    EXPECT_EQ(run({bytecode_type::i32}, {bytecode_type::i32}, {100}, add_selection), std::vector<uint64_t>{100});
}

TEST(select_lowering, comparison_further_away) {
    const auto add_selection = [](function_builder &builder, const registers &values) {
        const auto is_less = builder.comparisons.less_signed(values[0], values[1]);
        //this changes the flags of x64
        const auto sum = builder.integers.add(values[0], values[1]);

        return registers{builder.comparisons.select(is_less, sum, values[0])};
    };

    EXPECT_EQ(run({bytecode_type::i32, bytecode_type::i32}, {bytecode_type::i32}, {3, 9}, add_selection), std::vector<uint64_t>{12});
    EXPECT_EQ(run({bytecode_type::i32, bytecode_type::i32}, {bytecode_type::i32}, {9, 3}, add_selection), std::vector<uint64_t>{9});
}

TEST(select_lowering, two_with_the_same_comparison) {
    const auto add_selections = [](function_builder &builder, const registers &values) {
        const auto is_less = builder.comparisons.less_signed(values[0], values[1]);

        return registers{builder.comparisons.select(is_less, values[0], values[1]), builder.comparisons.select(is_less, values[1], values[0])};
    };

    EXPECT_EQ(run({bytecode_type::i16, bytecode_type::i16}, {bytecode_type::i16, bytecode_type::i16}, {3, 9}, add_selections), (std::vector<uint64_t>{3, 9}));
    EXPECT_EQ(run({bytecode_type::i16, bytecode_type::i16}, {bytecode_type::i16, bytecode_type::i16}, {9, 3}, add_selections), (std::vector<uint64_t>{3, 9}));
}

//the result of the comparison is one of the values, so it needs a register
TEST(select_lowering, chooses_the_result_of_the_comparison) {
    const auto add_selection = [](function_builder &builder, const registers &values) {
        const auto is_less = builder.comparisons.less_signed(values[0], values[1]);

        return registers{builder.comparisons.select(is_less, is_less, values[2])};
    };

    EXPECT_EQ(run({bytecode_type::i32, bytecode_type::i32, bytecode_type::boolean}, {bytecode_type::boolean}, {3, 9, 0}, add_selection), std::vector<uint64_t>{1});
    EXPECT_EQ(run({bytecode_type::i32, bytecode_type::i32, bytecode_type::boolean}, {bytecode_type::boolean}, {9, 3, 0}, add_selection), std::vector<uint64_t>{0});
}

TEST(select_lowering, bool_from_another_place) {
    const auto add_selection = [](function_builder &builder, const registers &values) {
        return registers{builder.comparisons.select(values[0], values[1], values[2])};
    };

    EXPECT_EQ(run({bytecode_type::boolean, bytecode_type::address, bytecode_type::address}, {bytecode_type::address}, {1, 16, 32}, add_selection), std::vector<uint64_t>{16});
    EXPECT_EQ(run({bytecode_type::boolean, bytecode_type::address, bytecode_type::address}, {bytecode_type::address}, {0, 16, 32}, add_selection), std::vector<uint64_t>{32});
}
