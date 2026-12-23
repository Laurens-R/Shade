//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstdint>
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
