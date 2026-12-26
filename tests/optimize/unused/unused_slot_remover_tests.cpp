//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <cstdint>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/unused/unused_code_remover.hpp>
#include <compiler/frontend/optimize/unused/unused_slot_remover.hpp>
#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/runtime_function.hpp>
#include <tests/bytecode/built_function.hpp>
#include <tests/optimize/optimized_function.hpp>

using shade::bytecode_type;

namespace {
    void remove_slots(shade::bytecode_function &function) {
        shade::unused_slot_remover::run(function);
        shade::unused_code_remover::run(function);
    }
}

TEST(unused_slot_remover, everything_that_is_only_written) {
    built_function test({.parameters = {bytecode_type::address, bytecode_type::i64}});
    auto &builder = test.builder;
    const auto address = builder.constants.slot_address(builder.add_slot(16, 8));
    const auto size = builder.constants.integer(bytecode_type::i64, 16);
    builder.memory.clear_memory(address, size);
    builder.memory.copy_memory(address, test.parameter(0), size);
    builder.memory.store(builder.constants.offset_address(address, 8), test.parameter(1));
    builder.memory.store(builder.constants.element_address(address, test.parameter(1), 8), test.parameter(1));
    builder.block_ends.return_values();

    expect_optimized(test.program, remove_slots, R"(

  block 0 (%0: address, %1: i64):
    return
)");
}

//only the slot that is read stays, and gets the number of the one before it
TEST(unused_slot_remover, slot_that_is_read_stays) {
    built_function test({.parameters = {bytecode_type::i32}, .results = {bytecode_type::i32}});
    auto &builder = test.builder;
    const auto unused = builder.constants.slot_address(builder.add_slot(8, 8));
    const auto used = builder.constants.slot_address(builder.add_slot(4, 4));
    builder.memory.store(unused, test.parameter(0));
    builder.memory.store(used, test.parameter(0));
    builder.block_ends.return_values({builder.memory.load(bytecode_type::i32, used)});

    expect_optimized(test.program, remove_slots, R"(
  slot 0: size 4, alignment 4

  block 0 (%0: i32):
    %1 = slot_address 0
    store i32 %1, 0, %0
    %2 = load i32 %1, 0
    return %2
)");
}

TEST(unused_slot_remover, address_that_is_known_somewhere_else_stays) {
    built_function test({.parameters = {bytecode_type::address}});
    auto &builder = test.builder;
    const auto stored = builder.constants.slot_address(builder.add_slot(8, 8));
    const auto passed = builder.constants.offset_address(builder.constants.slot_address(builder.add_slot(16, 8)), 8);
    const auto copied = builder.constants.slot_address(builder.add_slot(8, 8));
    const auto zero = builder.constants.integer(bytecode_type::i64, 0);
    test.set_position();

    for (const auto address : {stored, passed, copied}) {
        builder.memory.store(address, zero);
    }

    builder.memory.store(test.parameter(0), stored);
    builder.calls.call_runtime(shade::runtime_function::free_block, {passed});
    builder.memory.copy_memory(test.parameter(0), copied, builder.constants.integer(bytecode_type::i64, 8));
    builder.block_ends.return_values();

    expect_optimized(test.program, remove_slots, R"(
  slot 0: size 8, alignment 8
  slot 1: size 16, alignment 8
  slot 2: size 8, alignment 8

  block 0 (%0: address):
    %1 = slot_address 0
    %2 = slot_address 1
    %3 = offset_address %2, 8
    %4 = slot_address 2
    %5 = constant i64 0
    store i64 %1, 0, %5
    store i64 %3, 0, %5
    store i64 %4, 0, %5
    store address %0, 0, %1
    call_runtime free_block, %3 at 0:12
    %6 = constant i64 8
    copy_memory %0, %4, %6
    return
)");
}
