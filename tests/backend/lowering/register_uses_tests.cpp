//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <gtest/gtest.h>

#include <compiler/backend/program_memory.hpp>
#include <compiler/backend/targets/native/lowering/known_values.hpp>
#include <compiler/backend/targets/native/lowering/register_uses.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/bytecode/reachable_blocks.hpp>

#include "../executed_program.hpp"

using shade::block_number;
using shade::bytecode_type;
using shade::function_builder;
using shade::register_uses;

namespace {
    register_uses find_uses(const executed_program &program) {
        const auto &function = program.program.functions[0];
        const shade::reachable_blocks blocks(function);

        return {function, blocks, shade::known_values(function, blocks, shade::program_memory(program.program))};
    }
}

TEST(register_uses, counts_operands_and_arguments) {
    executed_program program;
    const auto function = program.add_function({.parameters = {bytecode_type::i32}, .results = {bytecode_type::i32}});
    function_builder builder(program.program, function);
    const auto parameter = builder.get_parameter(block_number{0}, 0);
    const auto end = builder.add_block({bytecode_type::i32, bytecode_type::i32});
    const auto sum = builder.integers.add(parameter, parameter);
    const auto unused = builder.integers.add(sum, parameter);
    builder.block_ends.jump(end, {sum, sum});
    builder.set_block(end);
    builder.block_ends.return_values({builder.get_parameter(end, 0)});
    auto uses = find_uses(program);

    EXPECT_EQ(uses.get_count(parameter), 3);
    EXPECT_EQ(uses.get_count(sum), 3);
    EXPECT_EQ(uses.get_count(unused), 0);
    EXPECT_FALSE(uses.remove_use(sum));
    EXPECT_FALSE(uses.remove_use(sum));
    EXPECT_TRUE(uses.remove_use(sum));
}

TEST(register_uses, only_a_value_of_one_block_can_give_its_register_back) {
    executed_program program;
    const auto function = program.add_function({.parameters = {bytecode_type::address}, .results = {bytecode_type::i32}});
    function_builder builder(program.program, function);
    const auto end = builder.add_block({bytecode_type::i32});
    const auto address = builder.memory.load(bytecode_type::address, builder.get_parameter(block_number{0}, 0));
    const auto other_address = builder.memory.load(bytecode_type::address, address);
    //this value needs the register of its address
    const auto field = builder.constants.offset_address(other_address, 4);
    const auto in_both = builder.memory.load(bytecode_type::i32, field);
    builder.block_ends.jump(end, {in_both});
    builder.set_block(end);
    builder.block_ends.return_values({builder.integers.add(in_both, builder.get_parameter(end, 0))});
    const auto uses = find_uses(program);

    EXPECT_TRUE(uses.is_in_one_block(address));
    EXPECT_TRUE(uses.is_in_one_block(field));
    EXPECT_FALSE(uses.is_in_one_block(other_address));
    EXPECT_FALSE(uses.is_in_one_block(in_both));
    EXPECT_FALSE(uses.is_in_one_block(builder.get_parameter(end, 0)));
}
