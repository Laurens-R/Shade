//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <variant>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/backend/program_memory.hpp>
#include <compiler/backend/targets/native/lowering/known_values.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/bytecode/reachable_blocks.hpp>

#include "../executed_program.hpp"

using shade::block_number;
using shade::bytecode_type;
using shade::function_builder;
using shade::known_value;
using shade::known_values;
using shade::machine_constant;
using shade::register_number;
using shade::register_place;
using shade::slot_place;

namespace {
    known_values find_known_values(const executed_program &program, const shade::program_memory &memory) {
        const auto &function = program.program.functions[0];

        return {function, shade::reachable_blocks(function), memory};
    }

    void expect_constant(const known_value &value, const uint64_t bits) {
        ASSERT_TRUE(std::holds_alternative<machine_constant>(value));
        EXPECT_EQ(std::get<machine_constant>(value).bits, bits);
    }

    void expect_slot(const known_value &value, const shade::slot_number slot, const uint32_t distance) {
        ASSERT_TRUE(std::holds_alternative<slot_place>(value));
        EXPECT_EQ(std::get<slot_place>(value).slot, slot);
        EXPECT_EQ(std::get<slot_place>(value).distance, distance);
    }

    void expect_register(const known_value &value, const register_number address, const uint64_t distance) {
        ASSERT_TRUE(std::holds_alternative<register_place>(value));
        EXPECT_EQ(std::get<register_place>(value).address, address);
        EXPECT_EQ(std::get<register_place>(value).distance, distance);
    }
}

TEST(known_values, constants_and_addresses) {
    executed_program program;
    program.program.constant_data = {"text"};
    program.program.module_variables = {{.path = "a", .size = 8, .alignment = 8}};
    const auto function = program.add_function({.parameters = {bytecode_type::address}});
    function_builder builder(program.program, function);
    auto &constants = builder.constants;
    const auto parameter = builder.get_parameter(block_number{0}, 0);
    (void) builder.add_slot(4, 4);
    const auto slot = builder.add_slot(32, 8);
    const auto integer = constants.integer(bytecode_type::i32, 7);
    const auto boolean = constants.boolean(true);
    const auto number = constants.floating_point(bytecode_type::f64, 0.5);
    const auto variable = constants.variable_address(shade::variable_number{0});
    const auto text = constants.data_address(shade::data_number{0});
    const auto place = constants.slot_address(slot);
    const auto loaded = builder.memory.load(bytecode_type::address, parameter);
    builder.block_ends.return_values();
    const shade::program_memory memory(program.program);
    const auto known = find_known_values(program, memory);

    expect_constant(known.get(integer), 7);
    expect_constant(known.get(boolean), 1);
    expect_constant(known.get(variable), memory.get_address(shade::variable_number{0}));
    expect_constant(known.get(text), memory.get_address(shade::data_number{0}));
    expect_slot(known.get(place), slot, 0);
    EXPECT_FALSE(known.contains(number));
    EXPECT_FALSE(known.contains(parameter));
    EXPECT_FALSE(known.contains(loaded));
}

TEST(known_values, offsets_are_added) {
    executed_program program;
    program.program.constant_data = {"text"};
    const auto function = program.add_function({.parameters = {bytecode_type::address}});
    function_builder builder(program.program, function);
    auto &constants = builder.constants;
    const auto parameter = builder.get_parameter(block_number{0}, 0);
    const auto slot = builder.add_slot(32, 8);
    const auto in_slot = constants.offset_address(constants.offset_address(constants.slot_address(slot), 8), 4);
    const auto in_object = constants.offset_address(constants.offset_address(parameter, 8), 4);
    const auto in_text = constants.offset_address(constants.offset_address(constants.data_address(shade::data_number{0}), 1), 1);
    //this is not in the slot, so it has to be calculated
    const auto outside = constants.offset_address(constants.slot_address(slot), 33);
    const auto from_outside = constants.offset_address(outside, 3);
    builder.block_ends.return_values();
    const shade::program_memory memory(program.program);
    const auto known = find_known_values(program, memory);

    expect_slot(known.get(in_slot), slot, 12);
    expect_register(known.get(in_object), parameter, 12);
    expect_constant(known.get(in_text), memory.get_address(shade::data_number{0}) + 2);
    EXPECT_FALSE(known.contains(outside));
    expect_register(known.get(from_outside), outside, 3);
}

TEST(known_values, value_of_a_later_block) {
    executed_program program;
    const auto function = program.add_function({});
    function_builder builder(program.program, function);
    const auto slot = builder.add_slot(32, 8);
    const auto user = builder.add_block();
    const auto maker = builder.add_block();
    builder.block_ends.jump(maker);
    builder.set_block(maker);
    const auto first = builder.constants.offset_address(builder.constants.slot_address(slot), 8);
    builder.block_ends.jump(user);
    builder.set_block(user);
    const auto second = builder.constants.offset_address(first, 8);
    builder.block_ends.return_values();
    const shade::program_memory memory(program.program);

    expect_slot(find_known_values(program, memory).get(second), slot, 16);
}

TEST(known_values, block_without_a_path_is_skipped) {
    executed_program program;
    const auto function = program.add_function({.parameters = {bytecode_type::address}});
    function_builder builder(program.program, function);
    const auto unreachable = builder.add_block();
    builder.block_ends.return_values();
    builder.set_block(unreachable);
    const auto address = builder.constants.offset_address(builder.get_parameter(block_number{0}, 0), 8);
    builder.block_ends.jump(unreachable);
    //there, a value can depend on itself
    auto &code = program.program.functions[0];
    code.operands[code.blocks[1].instructions[0].first_operand] = address;
    const shade::program_memory memory(program.program);

    EXPECT_FALSE(find_known_values(program, memory).contains(address));
}

TEST(known_values, simd_constants) {
    executed_program program;
    const auto function = program.add_function({});
    function_builder builder(program.program, function);
    (void) builder.simd.constant(bytecode_type::i8x16, std::vector<uint8_t>(16, 1));
    const auto value = builder.simd.constant(bytecode_type::i8x32, std::vector<uint8_t>(32, 1));
    const auto splat = builder.simd.splat(bytecode_type::i32x4, builder.constants.integer(bytecode_type::i32, 1));
    builder.block_ends.return_values();
    const shade::program_memory memory(program.program);
    const auto known = find_known_values(program, memory);

    EXPECT_EQ(std::get<shade::simd_data_number>(known.get(value)), shade::simd_data_number{1});
    EXPECT_FALSE(known.contains(splat));
}
