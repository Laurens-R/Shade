//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/limits.hpp>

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

TEST(function_lowering, largest_stack_and_largest_function) {
    //most values are not in a register, and are far from the stack pointer. A branch still has to reach the end of the function.
    constexpr size_t slot_size = shade::limits::maximum_slots_size - 8;
    constexpr size_t value_count = 60;
    executed_program program;
    const auto function = program.add_function({.parameters = {bytecode_type::boolean, bytecode_type::i64}, .results = {bytecode_type::i64}});
    const auto next = program.add_function({});
    function_builder builder(program.program, function);
    const auto body = builder.add_block();
    const auto end = builder.add_block({bytecode_type::i64});
    const auto slot = builder.add_slot(slot_size, 8);
    const auto address = builder.constants.slot_address(slot);
    const auto parameter = builder.get_parameter(block_number{0}, 1);
    builder.memory.store(address, parameter, slot_size - 8);
    builder.block_ends.branch(builder.get_parameter(block_number{0}, 0), {body, {}}, {end, {parameter}});

    builder.set_block(body);
    std::vector<shade::register_number> values;
    std::vector<uint64_t> expected_values;
    uint64_t expected = 5;

    for (size_t index = 0; index < value_count; index++) {
        values.push_back(builder.integers.add(builder.memory.load(bytecode_type::i64, address, slot_size - 8), builder.constants.integer(bytecode_type::i64, index)));
        expected_values.push_back(5 + index);
    }

    auto total = parameter;

    //every addition is 3 of the 32,768, and the rest of the function is smaller than 600
    for (size_t index = 0; index < 32'100 / 3; index++) {
        total = builder.integers.add(total, values[index * 7 % value_count]);
        values[index * 7 % value_count] = total;
        expected += expected_values[index * 7 % value_count];
        expected_values[index * 7 % value_count] = expected;
    }

    builder.block_ends.jump(end, {total});
    builder.set_block(end);
    builder.block_ends.return_values({builder.get_parameter(end, 0)});
    function_builder next_builder(program.program, next);
    next_builder.block_ends.return_values();
    program.generate();

    EXPECT_EQ(program.run({0, 5}), std::vector<uint64_t>{5});
    EXPECT_EQ(program.run({1, 5}), std::vector{expected});
    EXPECT_LE(program.machine->get_address(next) - program.machine->get_address(function), shade::limits::maximum_function_size * shade::limits::maximum_code_size_per_instruction);
    RecordProperty("code_size", static_cast<int>(program.machine->get_address(next) - program.machine->get_address(function)));
}

TEST(function_lowering, code_size_with_places_that_are_far_away) {
    //constants, and loads with an offset that does not fit, need the most code. Their values do not fit in the registers, and the largest slot is between those and the stack pointer.
    constexpr size_t value_count = 60;

    for (const bool is_load : {false, true}) {
        executed_program program;
        const auto function = program.add_function({.parameters = {bytecode_type::address}, .results = {bytecode_type::f64}});
        const auto next = program.add_function({});
        function_builder builder(program.program, function);
        (void) builder.add_slot(shade::limits::maximum_slots_size - 8, 8);
        const auto address = builder.get_parameter(block_number{0}, 0);
        size_t size = 0;
        std::vector<shade::register_number> old_values;

        while (size < 5000) {
            std::vector<shade::register_number> values;

            for (size_t index = 0; index < value_count; index++) {
                values.push_back(is_load ? builder.memory.load(bytecode_type::f64, address, 0x1234'5678'9ABC'DEF0 + index) : builder.constants.floating_point(bytecode_type::f64, 1.0 / static_cast<double>(size + index + 3)));
            }

            //every second value of the block before it moves to another place
            for (size_t index = 1; index < old_values.size(); index += 2) {
                values[index - 1] = old_values[index];
            }

            const auto block = builder.add_block(std::vector(value_count, bytecode_type::f64));
            builder.block_ends.jump(block, values);
            builder.set_block(block);
            old_values.clear();

            for (size_t index = 0; index < value_count; index++) {
                old_values.push_back(builder.get_parameter(block, index));
            }

            size += value_count * (is_load ? 3 : 2) + 1;
        }

        builder.block_ends.return_values({old_values.back()});
        function_builder next_builder(program.program, next);
        next_builder.block_ends.return_values();
        program.generate();

        const auto code_size = program.machine->get_address(next) - program.machine->get_address(function);
        EXPECT_LE(code_size, size * shade::limits::maximum_code_size_per_instruction) << is_load;
        RecordProperty(is_load ? "load_size" : "constant_size", std::to_string(static_cast<double>(code_size) / static_cast<double>(size)));
    }
}
