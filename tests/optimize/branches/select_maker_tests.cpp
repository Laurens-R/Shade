//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <algorithm>
#include <cstddef>
#include <functional>
#include <iterator>
#include <string>
#include <utility>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/branches/select_maker.hpp>
#include <compiler/frontend/optimize/branches/unreachable_block_remover.hpp>
#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_size.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/bytecode/opcode.hpp>
#include <shared/limits.hpp>
#include <tests/bytecode/built_function.hpp>
#include <tests/optimize/optimized_function.hpp>

using shade::block_number;
using shade::bytecode_type;
using shade::function_builder;
using shade::register_number;

namespace {
    using registers = std::vector<register_number>;
    using side_code = std::function<registers(function_builder &, const built_function &)>;

    void make_selects(shade::bytecode_function &function) {
        shade::select_maker::run(function, shade::limits::maximum_function_size);
        shade::unreachable_block_remover::run(function);
    }

    /// `return %0 < %1 ? ... : ...`, with a block for each side. The parameters %0 and %1 are an i32, and %2 is an address.
    struct choice {
        built_function test;
        block_number if_true;
        block_number if_false;
        block_number end;

        /// The types are those of the values that each side gives.
        choice(const std::vector<bytecode_type> &types, const side_code &add_true, const side_code &add_false) : test({.parameters = {bytecode_type::i32, bytecode_type::i32, bytecode_type::address}, .results = {types.begin(), types.begin() + get_result_count(types)}}) {
            auto &builder = test.builder;
            test.set_position();
            if_true = builder.add_block();
            if_false = builder.add_block();
            end = builder.add_block(types);
            builder.block_ends.branch(builder.comparisons.less_signed(test.parameter(0), test.parameter(1)), {.block = if_true, .arguments = {}}, {.block = if_false, .arguments = {}});

            builder.set_block(if_true);
            builder.block_ends.jump(end, add_true(builder, test));
            builder.set_block(if_false);
            builder.block_ends.jump(end, add_false(builder, test));

            builder.set_block(end);
            registers results;

            for (ptrdiff_t index = 0; index < get_result_count(types); ++index) {
                results.push_back(builder.get_parameter(end, static_cast<size_t>(index)));
            }

            builder.block_ends.return_values(results);
        }

        /// A function has at most two results.
        static ptrdiff_t get_result_count(const std::vector<bytecode_type> &types) {
            return std::min(std::ssize(types), ptrdiff_t{2});
        }

        [[nodiscard]] bool is_replaced(const size_t room = shade::limits::maximum_function_size) {
            EXPECT_EQ(test.find_error(), "");
            shade::select_maker::run(test.function(), room);
            EXPECT_EQ(test.find_error(), "");

            return test.function().blocks[0].instructions.back().operation == shade::opcode::jump;
        }
    };

    registers get_first(function_builder &, const built_function &test) {
        return {test.parameter(0)};
    }

    registers get_second(function_builder &, const built_function &test) {
        return {test.parameter(1)};
    }

    /// Whether a side with only this value is replaced.
    bool is_replaced(const std::function<register_number(function_builder &, const built_function &)> &add_value) {
        return choice({bytecode_type::i32}, [&](function_builder &builder, const built_function &test) { return registers{add_value(builder, test)}; }, get_second).is_replaced();
    }

    /// Adds calculations that each use the result of the one before.
    side_code add_calculations(const size_t count) {
        return [count](function_builder &builder, const built_function &test) {
            auto value = test.parameter(0);

            for (size_t index = 0; index < count; ++index) {
                value = builder.integers.add(value, test.parameter(1));
            }

            return registers{value};
        };
    }
}

TEST(select_maker, two_blocks_in_between) {
    choice smallest({bytecode_type::i32}, get_first, get_second);

    expect_optimized(smallest.test.program, make_selects, R"(

  block 0 (%0: i32, %1: i32, %2: address):
    %3 = less_signed i32 %0, %1
    %4 = select i32 %3, %0, %1
    jump block 1(%4)

  block 1 (%5: i32):
    return %5
)");
}

//an `if` without `else`: one side goes directly to the block after it
TEST(select_maker, one_block_in_between) {
    for (const bool is_condition_inverted : {false, true}) {
        built_function test({.parameters = {bytecode_type::boolean, bytecode_type::i64}, .results = {bytecode_type::i64}});
        auto &builder = test.builder;
        const auto side = builder.add_block();
        const auto end = builder.add_block({bytecode_type::i64});
        const shade::jump_target to_side = {.block = side, .arguments = {}};
        const shade::jump_target to_end = {.block = end, .arguments = {test.parameter(1)}};
        is_condition_inverted ? builder.block_ends.branch(test.parameter(0), to_end, to_side) : builder.block_ends.branch(test.parameter(0), to_side, to_end);
        builder.set_block(side);
        builder.block_ends.jump(end, {builder.integers.negate(test.parameter(1))});
        builder.set_block(end);
        builder.block_ends.return_values({builder.get_parameter(end, 0)});

        expect_optimized(test.program, make_selects, std::string(R"(

  block 0 (%0: bool, %1: i64):
    %2 = negate i64 %1
    %3 = select i64 %0, )") + (is_condition_inverted ? "%1, %2" : "%2, %1") + R"(
    jump block 1(%3)

  block 1 (%4: i64):
    return %4
)");
    }
}

TEST(select_maker, no_block_in_between) {
    built_function test({.parameters = {bytecode_type::boolean, bytecode_type::f64, bytecode_type::f64}, .results = {bytecode_type::f64}});
    auto &builder = test.builder;
    const auto end = builder.add_block({bytecode_type::f64});
    builder.block_ends.branch(test.parameter(0), {.block = end, .arguments = {test.parameter(1)}}, {.block = end, .arguments = {test.parameter(2)}});
    builder.set_block(end);
    builder.block_ends.return_values({builder.get_parameter(end, 0)});

    expect_optimized(test.program, make_selects, R"(

  block 0 (%0: bool, %1: f64, %2: f64):
    %3 = select f64 %0, %1, %2
    jump block 1(%3)

  block 1 (%4: f64):
    return %4
)");
}

//the comparison stays directly before the first `select`, and the equal argument needs none
TEST(select_maker, instructions_and_several_parameters) {
    choice values({bytecode_type::i32, bytecode_type::address, bytecode_type::i32}, [](function_builder &builder, const built_function &test) {
        return registers{builder.integers.add(test.parameter(0), builder.constants.integer(bytecode_type::i32, 5)), test.parameter(2), test.parameter(0)};
    }, [](function_builder &builder, const built_function &test) {
        return registers{builder.integers.negate(test.parameter(1)), test.parameter(2), test.parameter(1)};
    });

    expect_optimized(values.test.program, make_selects, R"(

  block 0 (%0: i32, %1: i32, %2: address):
    %3 = constant i32 5
    %4 = add i32 %0, %3
    %5 = negate i32 %1
    %6 = less_signed i32 %0, %1
    %7 = select i32 %6, %4, %5
    %8 = select i32 %6, %0, %1
    jump block 1(%7, %2, %8)

  block 1 (%9: i32, %10: address, %11: i32):
    return %9, %10
)");
}

//the side needs the result of the comparison, so it cannot go before it
TEST(select_maker, comparison_with_another_use) {
    built_function test({.parameters = {bytecode_type::i32, bytecode_type::i32}, .results = {bytecode_type::i32}});
    auto &builder = test.builder;
    const auto side = builder.add_block();
    const auto end = builder.add_block({bytecode_type::i32});
    const auto is_less = builder.comparisons.less_signed(test.parameter(0), test.parameter(1));
    builder.block_ends.branch(is_less, {.block = side, .arguments = {}}, {.block = end, .arguments = {test.parameter(1)}});
    builder.set_block(side);
    builder.block_ends.jump(end, {builder.conversions.extend_unsigned(is_less, bytecode_type::i32)});
    builder.set_block(end);
    builder.block_ends.return_values({builder.get_parameter(end, 0)});

    expect_optimized(test.program, make_selects, R"(

  block 0 (%0: i32, %1: i32):
    %2 = less_signed i32 %0, %1
    %3 = extend_unsigned i32 %2
    %4 = select i32 %2, %3, %1
    jump block 1(%4)

  block 1 (%5: i32):
    return %5
)");
}

//a loop can continue with its own start
TEST(select_maker, both_sides_continue_with_the_block_itself) {
    built_function test({.parameters = {bytecode_type::i32}});
    auto &builder = test.builder;
    const auto loop = builder.add_block({bytecode_type::i32});
    builder.block_ends.jump(loop, {test.parameter(0)});
    builder.set_block(loop);
    const auto value = builder.get_parameter(loop, 0);
    const auto next = builder.integers.negate(value);
    builder.block_ends.branch(builder.comparisons.less_signed(value, next), {.block = loop, .arguments = {next}}, {.block = loop, .arguments = {value}});

    expect_optimized(test.program, make_selects, R"(

  block 0 (%0: i32):
    jump block 1(%0)

  block 1 (%1: i32):
    %2 = negate i32 %1
    %3 = less_signed i32 %1, %2
    %4 = select i32 %3, %2, %1
    jump block 1(%4)
)");
}

TEST(select_maker, instructions_that_may_not_always_run) {
    EXPECT_TRUE(is_replaced([](function_builder &builder, const built_function &test) { return builder.integers.multiply(test.parameter(0), test.parameter(1)); }));
    EXPECT_FALSE(is_replaced([](function_builder &builder, const built_function &test) { return builder.integers.divide_signed(test.parameter(0), test.parameter(1)); }));
    EXPECT_FALSE(is_replaced([](function_builder &builder, const built_function &test) { return builder.integers.divide_unsigned(test.parameter(0), test.parameter(1)); }));
    EXPECT_FALSE(is_replaced([](function_builder &builder, const built_function &test) { return builder.integers.remainder_signed(test.parameter(0), test.parameter(1)); }));
    EXPECT_FALSE(is_replaced([](function_builder &builder, const built_function &test) { return builder.integers.remainder_unsigned(test.parameter(0), test.parameter(1)); }));
    EXPECT_FALSE(is_replaced([](function_builder &builder, const built_function &test) { return builder.memory.load(bytecode_type::i32, test.parameter(2)); }));
    EXPECT_FALSE(is_replaced([](function_builder &builder, const built_function &test) {
        builder.memory.store(test.parameter(2), test.parameter(0));

        return test.parameter(0);
    }));
    EXPECT_FALSE(is_replaced([](function_builder &builder, const built_function &test) {
        builder.checks.check_null(test.parameter(2));

        return test.parameter(0);
    }));
    EXPECT_FALSE(is_replaced([](function_builder &builder, const built_function &test) {
        return builder.calls.call(shade::function_number{0}, {test.parameter(0), test.parameter(1), test.parameter(2)})[0];
    }));
}

TEST(select_maker, division_of_floating_point_numbers_stays) {
    const auto add_number = [](function_builder &builder, const built_function &test) {
        return builder.conversions.signed_to_float(test.parameter(0), bytecode_type::f64);
    };

    EXPECT_TRUE(choice({bytecode_type::f64}, [&](function_builder &builder, const built_function &test) { return registers{add_number(builder, test)}; }, [&](function_builder &builder, const built_function &test) { return registers{add_number(builder, test)}; }).is_replaced());
    EXPECT_FALSE(choice({bytecode_type::f64}, [&](function_builder &builder, const built_function &test) {
        const auto number = add_number(builder, test);

        return registers{builder.floats.divide(number, number)};
    }, [](function_builder &builder, const built_function &) { return registers{builder.constants.floating_point(bytecode_type::f64, 1.0)}; }).is_replaced());
    EXPECT_FALSE(choice({bytecode_type::f64}, [&](function_builder &builder, const built_function &test) {
        const auto number = add_number(builder, test);

        return registers{builder.floats.remainder(number, number)};
    }, [](function_builder &builder, const built_function &) { return registers{builder.constants.floating_point(bytecode_type::f64, 1.0)}; }).is_replaced());
}

TEST(select_maker, bool_stays) {
    const auto add_constant = [](const bool value) {
        return [value](function_builder &builder, const built_function &) { return registers{builder.constants.boolean(value)}; };
    };

    EXPECT_FALSE(choice({bytecode_type::boolean}, add_constant(true), add_constant(false)).is_replaced());
}

TEST(select_maker, simd_value_stays) {
    const auto add_value = [](const uint64_t value) {
        return [value](function_builder &builder, const built_function &) { return registers{builder.simd.splat(bytecode_type::i32x4, builder.constants.integer(bytecode_type::i32, value))}; };
    };

    EXPECT_FALSE(choice({bytecode_type::i32x4}, add_value(1), add_value(2)).is_replaced());
}

//only the innermost of choices inside each other is replaced
TEST(select_maker, side_with_a_select_stays) {
    EXPECT_FALSE(is_replaced([](function_builder &builder, const built_function &test) { return builder.comparisons.select(builder.constants.boolean(true), test.parameter(0), test.parameter(1)); }));
}

TEST(select_maker, side_that_something_else_continues_with_stays) {
    choice values({bytecode_type::i32}, get_first, get_second);
    auto &builder = values.test.builder;
    const auto start = builder.add_block();
    const auto other = builder.add_block();
    //block 0 goes to the choice or to one of its sides
    auto &first_instructions = values.test.function().blocks[0].instructions;
    auto &start_instructions = values.test.function().blocks[shade::get_index(start)].instructions;
    std::swap(first_instructions, start_instructions);
    builder.set_block(other);
    builder.block_ends.jump(values.if_true);
    builder.set_block(block_number{0});
    builder.block_ends.branch(builder.comparisons.equal(values.test.parameter(0), values.test.parameter(1)), {.block = start, .arguments = {}}, {.block = other, .arguments = {}});
    ASSERT_EQ(values.test.find_error(), "");

    make_selects(values.test.function());
    EXPECT_EQ(values.test.find_error(), "");
    EXPECT_EQ(values.test.function().blocks[shade::get_index(start)].instructions.back().operation, shade::opcode::branch);
}

//block 4 has no path to it
TEST(select_maker, target_without_a_path_does_not_count) {
    choice values({bytecode_type::i32}, get_first, get_second);
    auto &builder = values.test.builder;
    builder.set_block(builder.add_block());
    builder.block_ends.jump(values.if_true);

    EXPECT_TRUE(values.is_replaced());
}

TEST(select_maker, maximum_number_of_instructions) {
    //one of them is the `select`
    constexpr size_t maximum = shade::limits::maximum_select_instruction_count - 1;

    EXPECT_TRUE(choice({bytecode_type::i32}, add_calculations(maximum), get_second).is_replaced());
    EXPECT_FALSE(choice({bytecode_type::i32}, add_calculations(maximum + 1), get_second).is_replaced());
    EXPECT_FALSE(choice({bytecode_type::i32}, add_calculations(maximum), add_calculations(1)).is_replaced());
}

TEST(select_maker, constants_do_not_count) {
    const auto add_constants = [](function_builder &builder, const built_function &) {
        for (uint64_t value = 0; value < shade::limits::maximum_select_instruction_count; ++value) {
            builder.constants.integer(bytecode_type::i32, value);
        }

        return registers{builder.constants.integer(bytecode_type::i32, 100)};
    };

    EXPECT_TRUE(choice({bytecode_type::i32}, add_constants, get_second).is_replaced());
}

//the earlier passes leave these, and they are removed at the end
TEST(select_maker, instructions_without_a_use_do_not_count) {
    const auto add_unused = [](function_builder &builder, const built_function &test) {
        const auto slot = builder.add_slot(16, 8);

        for (size_t count = 0; count < shade::limits::maximum_select_instruction_count; ++count) {
            //the first address is only used by the second one
            builder.constants.offset_address(builder.constants.slot_address(slot), 8);
        }

        return registers{builder.integers.negate(test.parameter(0))};
    };

    EXPECT_TRUE(choice({bytecode_type::i32}, add_unused, get_second).is_replaced());
}

//the room is exactly how much larger the function becomes, before the blocks in between are removed
TEST(select_maker, largest_function) {
    const auto create_choice = [] {
        return choice({bytecode_type::i32, bytecode_type::i32}, [](function_builder &, const built_function &test) { return registers{test.parameter(0), test.parameter(1)}; }, [](function_builder &, const built_function &test) { return registers{test.parameter(1), test.parameter(0)}; });
    };

    auto measured = create_choice();
    const size_t old_size = shade::bytecode_size::get_size(measured.test.function());
    ASSERT_TRUE(measured.is_replaced());
    const size_t room = shade::bytecode_size::get_size(measured.test.function()) - old_size;

    EXPECT_TRUE(create_choice().is_replaced(room));
    EXPECT_FALSE(create_choice().is_replaced(room - 1));
}
