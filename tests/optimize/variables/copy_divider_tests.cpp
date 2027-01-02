//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include <cstddef>
#include <limits>
#include <string_view>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/variables/copy_divider.hpp>
#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/runtime_function.hpp>
#include <tests/bytecode/built_function.hpp>
#include <tests/optimize/optimized_function.hpp>

using shade::bytecode_type;

namespace {
    void expect_divided(built_function &test, const std::string_view text, const size_t room = std::numeric_limits<size_t>::max()) {
        const auto divide_copies = [room](shade::bytecode_function &function) {
            shade::copy_divider::run(function, room);
        };

        expect_optimized(test.program, divide_copies, text);
    }
}

TEST(copy_divider, copies_from_and_to_other_memory) {
    built_function test({.parameters = {bytecode_type::address}});
    auto &builder = test.builder;
    const auto slot = builder.constants.slot_address(builder.add_slot(16, 8));
    const auto size = builder.constants.integer(bytecode_type::i64, 16);
    builder.memory.copy_memory(slot, test.parameter(0), size);
    const auto value = builder.memory.load(bytecode_type::i64, slot);
    builder.memory.store(slot, value, 8);
    builder.memory.copy_memory(test.parameter(0), slot, size);
    builder.block_ends.return_values();

    expect_divided(test, R"(
  slot 0: size 16, alignment 8

  block 0 (%0: address):
    %1 = slot_address 0
    %2 = constant i64 16
    %3 = load i64 %0, 0
    %4 = load i64 %0, 8
    store i64 %1, 0, %3
    store i64 %1, 8, %4
    %5 = load i64 %1, 0
    store i64 %1, 8, %5
    %6 = load i64 %1, 0
    %7 = load i64 %1, 8
    store i64 %0, 0, %6
    store i64 %0, 8, %7
    return
)");
}

TEST(copy_divider, copy_between_two_slots) {
    built_function test({.results = {bytecode_type::f32}});
    auto &builder = test.builder;
    const auto first = builder.constants.slot_address(builder.add_slot(8, 4));
    const auto second = builder.constants.slot_address(builder.add_slot(8, 4));
    builder.memory.copy_memory(second, first, builder.constants.integer(bytecode_type::i64, 8));
    builder.block_ends.return_values({builder.memory.load(bytecode_type::f32, second, 4)});

    expect_divided(test, R"(
  slot 0: size 8, alignment 4
  slot 1: size 8, alignment 4

  block 0:
    %0 = slot_address 0
    %1 = slot_address 1
    %2 = constant i64 8
    %3 = load i32 %0, 0
    %4 = load f32 %0, 4
    store i32 %1, 0, %3
    store f32 %1, 4, %4
    %5 = load f32 %1, 4
    return %5
)");
}

TEST(copy_divider, copy_of_0_bytes) {
    built_function test({.parameters = {bytecode_type::address}, .results = {bytecode_type::i64}});
    auto &builder = test.builder;
    const auto slot = builder.constants.slot_address(builder.add_slot(8, 8));
    builder.memory.copy_memory(slot, test.parameter(0), builder.constants.integer(bytecode_type::i64, 0));
    builder.block_ends.return_values({builder.memory.load(bytecode_type::i64, slot)});

    expect_divided(test, R"(
  slot 0: size 8, alignment 8

  block 0 (%0: address):
    %1 = slot_address 0
    %2 = constant i64 0
    %3 = load i64 %1, 0
    return %3
)");
}

//what other code can see between the calls must not change
TEST(copy_divider, copy_between_two_calls) {
    built_function test({.parameters = {bytecode_type::address}});
    test.set_position();
    auto &builder = test.builder;
    const auto slot = builder.constants.slot_address(builder.add_slot(8, 8));
    builder.memory.store(slot, builder.constants.integer(bytecode_type::i64, 5));
    builder.calls.call_runtime(shade::runtime_function::free_block, {test.parameter(0)});
    builder.memory.copy_memory(test.parameter(0), slot, builder.constants.integer(bytecode_type::i64, 8));
    builder.calls.call_runtime(shade::runtime_function::free_block, {test.parameter(0)});
    builder.block_ends.return_values();

    expect_divided(test, R"(
  slot 0: size 8, alignment 8

  block 0 (%0: address):
    %1 = slot_address 0
    %2 = constant i64 5
    store i64 %1, 0, %2
    call_runtime free_block, %0 at 0:12
    %3 = constant i64 8
    %4 = load i64 %1, 0
    store i64 %0, 0, %4
    call_runtime free_block, %0 at 0:12
    return
)");
}

//two parts of a load with one operand and a store with two
TEST(copy_divider, room_in_the_function) {
    const auto expect_with_room = [](const size_t room, const std::string_view text) {
        built_function test({.parameters = {bytecode_type::address}, .results = {bytecode_type::i32}});
        auto &builder = test.builder;
        const auto slot = builder.constants.slot_address(builder.add_slot(8, 4));
        builder.memory.copy_memory(slot, test.parameter(0), builder.constants.integer(bytecode_type::i64, 8));
        builder.block_ends.return_values({builder.memory.load(bytecode_type::i32, slot)});

        expect_divided(test, text, room);
    };

    expect_with_room(10, R"(
  slot 0: size 8, alignment 4

  block 0 (%0: address):
    %1 = slot_address 0
    %2 = constant i64 8
    %3 = load i32 %0, 0
    %4 = load i32 %0, 4
    store i32 %1, 0, %3
    store i32 %1, 4, %4
    %5 = load i32 %1, 0
    return %5
)");
    expect_with_room(9, R"(
  slot 0: size 8, alignment 4

  block 0 (%0: address):
    %1 = slot_address 0
    %2 = constant i64 8
    copy_memory %1, %0, %2
    %3 = load i32 %1, 0
    return %3
)");
}
