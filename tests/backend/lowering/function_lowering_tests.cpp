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


TEST(function_lowering, sum_with_a_loop) {
    //the example of translation.md, with its variables on the stack
    executed_program program;
    const auto function = program.add_function({.parameters = {bytecode_type::i32}, .results = {bytecode_type::i32}});
    function_builder builder(program.program, function);
    const auto n = builder.add_slot(4, 4);
    const auto total = builder.add_slot(4, 4);
    const auto condition = builder.add_block();
    const auto body = builder.add_block();
    const auto end = builder.add_block();

    builder.memory.store(builder.constants.slot_address(n), builder.get_parameter(block_number{0}, 0));
    builder.memory.store(builder.constants.slot_address(total), builder.constants.integer(bytecode_type::i32, 0));
    builder.block_ends.jump(condition);

    builder.set_block(condition);
    const auto is_positive = builder.comparisons.less_signed(builder.constants.integer(bytecode_type::i32, 0), builder.memory.load(bytecode_type::i32, builder.constants.slot_address(n)));
    builder.block_ends.branch(is_positive, {body, {}}, {end, {}});

    builder.set_block(body);
    const auto old_n = builder.memory.load(bytecode_type::i32, builder.constants.slot_address(n));
    const auto sum = builder.integers.add(builder.memory.load(bytecode_type::i32, builder.constants.slot_address(total)), old_n);
    builder.memory.store(builder.constants.slot_address(total), sum);
    builder.memory.store(builder.constants.slot_address(n), builder.integers.subtract(old_n, builder.constants.integer(bytecode_type::i32, 1)));
    builder.block_ends.jump(condition);

    builder.set_block(end);
    builder.block_ends.return_values({builder.memory.load(bytecode_type::i32, builder.constants.slot_address(total))});
    program.generate();

    EXPECT_EQ(program.run({100}), std::vector<uint64_t>{5050});
    EXPECT_EQ(program.run({0}), std::vector<uint64_t>{0});
}

TEST(function_lowering, many_parameters) {
    //more than the machine layer can pass directly, and one that just fits
    for (const size_t count : std::vector<size_t>{32, 33, 40}) {
        executed_program program;
        const std::vector parameters(count, bytecode_type::i32);
        const auto caller = program.add_function({.parameters = parameters, .results = {bytecode_type::i32}});
        const auto callee = program.add_function({.parameters = parameters, .results = {bytecode_type::i32}});
        std::vector<shade::register_number> values;
        std::vector<uint64_t> arguments;
        uint64_t expected = 0;

        function_builder caller_builder(program.program, caller);

        for (size_t index = 0; index < count; index++) {
            values.push_back(caller_builder.get_parameter(block_number{0}, index));
            arguments.push_back(index + 1);
            expected = expected * 3 + index + 1;
        }

        caller_builder.block_ends.return_values(caller_builder.calls.call(callee, values));

        function_builder builder(program.program, callee);
        auto total = builder.constants.integer(bytecode_type::i32, 0);

        for (size_t index = 0; index < count; index++) {
            total = builder.integers.add(builder.integers.multiply(total, builder.constants.integer(bytecode_type::i32, 3)), builder.get_parameter(block_number{0}, index));
        }

        builder.block_ends.return_values({total});
        program.generate();

        EXPECT_EQ(program.run(arguments), std::vector{expected & 0xFFFF'FFFF}) << count;
    }
}

TEST(function_lowering, block_without_a_path) {
    executed_program program;
    const auto function = program.add_function({.results = {bytecode_type::i32}});
    function_builder builder(program.program, function);
    const auto unused = builder.add_block({bytecode_type::i32});
    builder.block_ends.return_values({builder.constants.integer(bytecode_type::i32, 1)});
    builder.set_block(unused);
    builder.block_ends.return_values({builder.get_parameter(unused, 0)});
    program.generate();

    EXPECT_EQ(program.run({}), std::vector<uint64_t>{1});
}

TEST(function_lowering, slots_of_every_size) {
    executed_program program;
    const auto function = program.add_function({.results = {bytecode_type::address, bytecode_type::address}});
    function_builder builder(program.program, function);
    const auto empty = builder.add_slot(0, 1);
    const auto large = builder.add_slot(100'000, 16);
    builder.memory.store(builder.constants.slot_address(large), builder.constants.integer(bytecode_type::i64, 1), 99'992);
    builder.block_ends.return_values({builder.constants.slot_address(empty), builder.constants.slot_address(large)});
    program.generate();
    const auto results = program.run({});

    EXPECT_NE(results[0], 0);
    EXPECT_EQ(results[1] % 16, 0);
}
