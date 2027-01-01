//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <cstddef>
#include <cstdint>
#include <limits>
#include <string_view>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/unused/unused_code_remover.hpp>
#include <compiler/frontend/optimize/variables/slot_remover.hpp>
#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_printer.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <tests/bytecode/built_function.hpp>
#include <tests/optimize/optimized_function.hpp>

using shade::bytecode_type;

namespace {
    /// Removes the slots of the function, and compares what is left.
    void expect_without_slots(built_function &test, const std::string_view text) {
        const auto remove_slots = [&test](shade::bytecode_function &function) {
            shade::slot_remover::run(test.program, function, std::numeric_limits<size_t>::max());
            shade::unused_code_remover::run(function);
        };

        expect_optimized(test.program, remove_slots, text);
    }
}

TEST(slot_remover, load_gets_the_last_stored_value) {
    built_function test({.parameters = {bytecode_type::i32}, .results = {bytecode_type::i32}});
    auto &builder = test.builder;
    const auto address = builder.constants.slot_address(builder.add_slot(4, 4));
    builder.memory.store(address, test.parameter(0));
    const auto first = builder.memory.load(bytecode_type::i32, address);
    builder.memory.store(address, builder.integers.add(first, first));
    builder.block_ends.return_values({builder.memory.load(bytecode_type::i32, address)});

    expect_without_slots(test, R"(

  block 0 (%0: i32):
    %1 = add i32 %0, %0
    return %1
)");
}

TEST(slot_remover, parts_that_are_cleared) {
    built_function test({.parameters = {bytecode_type::address}, .results = {bytecode_type::address, bytecode_type::i64}});
    auto &builder = test.builder;
    const auto address = builder.constants.slot_address(builder.add_slot(16, 8));
    builder.memory.store(address, test.parameter(0));
    builder.memory.clear_memory(builder.constants.offset_address(address, 8), builder.constants.integer(bytecode_type::i64, 8));
    builder.block_ends.return_values({builder.memory.load(bytecode_type::address, address), builder.memory.load(bytecode_type::i64, address, 8)});

    expect_without_slots(test, R"(

  block 0 (%0: address):
    %1 = constant i64 0
    return %0, %1
)");
}

//the variables of a function that adds 1 to n
TEST(slot_remover, loop) {
    built_function test({.parameters = {bytecode_type::i32}, .results = {bytecode_type::i32}});
    auto &builder = test.builder;
    const auto condition = builder.add_block();
    const auto body = builder.add_block();
    const auto end = builder.add_block();
    const auto counter = builder.constants.slot_address(builder.add_slot(4, 4));
    const auto total = builder.constants.slot_address(builder.add_slot(4, 4));
    const auto zero = builder.constants.integer(bytecode_type::i32, 0);
    builder.memory.store(counter, test.parameter(0));
    builder.memory.store(total, zero);
    builder.block_ends.jump(condition);

    builder.set_block(condition);
    builder.block_ends.branch(builder.comparisons.less_signed(zero, builder.memory.load(bytecode_type::i32, counter)), {.block = body, .arguments = {}}, {.block = end, .arguments = {}});

    builder.set_block(body);
    builder.memory.store(total, builder.integers.add(builder.memory.load(bytecode_type::i32, total), builder.memory.load(bytecode_type::i32, counter)));
    builder.memory.store(counter, builder.integers.subtract(builder.memory.load(bytecode_type::i32, counter), builder.constants.integer(bytecode_type::i32, 1)));
    builder.block_ends.jump(condition);

    builder.set_block(end);
    builder.block_ends.return_values({builder.memory.load(bytecode_type::i32, total)});

    expect_without_slots(test, R"(

  block 0 (%0: i32):
    %1 = constant i32 0
    jump block 1(%0, %1)

  block 1 (%2: i32, %3: i32):
    %4 = less_signed i32 %1, %2
    branch %4, block 2, block 3

  block 2:
    %5 = add i32 %3, %2
    %6 = constant i32 1
    %7 = subtract i32 %2, %6
    jump block 1(%7, %5)

  block 3:
    return %3
)");
}

TEST(slot_remover, value_of_only_one_path) {
    built_function test({.parameters = {bytecode_type::boolean, bytecode_type::i32}, .results = {bytecode_type::i32}});
    auto &builder = test.builder;
    const auto writing = builder.add_block();
    const auto end = builder.add_block({bytecode_type::boolean});
    const auto address = builder.constants.slot_address(builder.add_slot(4, 4));
    builder.block_ends.branch(test.parameter(0), {.block = writing, .arguments = {}}, {.block = end, .arguments = {test.parameter(0)}});

    builder.set_block(writing);
    builder.memory.store(address, test.parameter(1));
    builder.block_ends.jump(end, {test.parameter(0)});

    builder.set_block(end);
    builder.block_ends.return_values({builder.memory.load(bytecode_type::i32, address)});

    expect_without_slots(test, R"(

  block 0 (%0: bool, %1: i32):
    %2 = constant i32 0
    branch %0, block 1, block 2(%2)

  block 1:
    jump block 2(%1)

  block 2 (%3: i32):
    return %3
)");
}

//the value of one branch is not that of the block next to it
TEST(slot_remover, value_of_another_branch_is_not_used) {
    built_function test({.parameters = {bytecode_type::boolean, bytecode_type::i32, bytecode_type::i32}, .results = {bytecode_type::i32}});
    auto &builder = test.builder;
    const auto writing = builder.add_block();
    const auto other = builder.add_block();
    const auto address = builder.constants.slot_address(builder.add_slot(4, 4));
    builder.memory.store(address, test.parameter(1));
    builder.block_ends.branch(test.parameter(0), {.block = writing, .arguments = {}}, {.block = other, .arguments = {}});

    for (const auto block : {writing, other}) {
        builder.set_block(block);

        if (block == writing) {
            builder.memory.store(address, test.parameter(2));
        }

        builder.block_ends.return_values({builder.memory.load(bytecode_type::i32, address)});
    }

    expect_without_slots(test, R"(

  block 0 (%0: bool, %1: i32, %2: i32):
    branch %0, block 1, block 2

  block 1:
    return %2

  block 2:
    return %1
)");
}

TEST(slot_remover, block_without_a_path_to_it) {
    built_function test({.parameters = {bytecode_type::i32}, .results = {bytecode_type::i32}});
    auto &builder = test.builder;
    const auto unreachable = builder.add_block();
    const auto end = builder.add_block();
    const auto address = builder.constants.slot_address(builder.add_slot(4, 4));
    builder.memory.store(address, test.parameter(0));
    builder.block_ends.jump(end);
    builder.set_block(unreachable);
    const auto value = builder.memory.load(bytecode_type::i32, address);
    builder.memory.store(address, builder.integers.add(value, value));
    builder.block_ends.jump(end);
    builder.set_block(end);
    builder.block_ends.return_values({builder.memory.load(bytecode_type::i32, address)});

    expect_without_slots(test, R"(

  block 0 (%0: i32):
    jump block 2

  block 1:
    jump block 2

  block 2:
    return %0
)");
}

TEST(slot_remover, function_without_room_stays) {
    built_function test({.parameters = {bytecode_type::i32}, .results = {bytecode_type::i32}});
    auto &builder = test.builder;
    const auto address = builder.constants.slot_address(builder.add_slot(4, 4));
    builder.memory.store(address, test.parameter(0));
    builder.block_ends.return_values({builder.memory.load(bytecode_type::i32, address)});

    const auto before = shade::bytecode_printer::print(test.program, shade::function_number{0});
    shade::slot_remover::run(test.program, test.function(), 0);
    EXPECT_EQ(shade::bytecode_printer::print(test.program, shade::function_number{0}), before);
}

TEST(slot_remover, elements_of_a_simd_value) {
    built_function test({.parameters = {bytecode_type::i32x4, bytecode_type::i32}, .results = {bytecode_type::i32x4}});
    auto &builder = test.builder;
    const auto address = builder.constants.slot_address(builder.add_slot(16, 16));
    builder.memory.store(address, test.parameter(0));
    builder.memory.store(builder.constants.element_address(address, builder.constants.integer(bytecode_type::i64, 3), 4), test.parameter(1));
    const auto changed = builder.integers.add(builder.memory.load(bytecode_type::i32, address, 4), test.parameter(1));
    builder.memory.store(address, changed, 4);
    builder.block_ends.return_values({builder.memory.load(bytecode_type::i32x4, address)});

    expect_without_slots(test, R"(

  block 0 (%0: i32x4, %1: i32):
    %2 = simd_insert i32x4 %0, 3, %1
    %3 = simd_extract i32x4 %2, 1
    %4 = add i32 %3, %1
    %5 = simd_insert i32x4 %2, 1, %4
    return %5
)");
}

TEST(slot_remover, element_of_a_simd_value_without_a_store) {
    built_function test({.parameters = {bytecode_type::f64}, .results = {bytecode_type::f64x4}});
    auto &builder = test.builder;
    const auto address = builder.constants.slot_address(builder.add_slot(32, 16));
    builder.memory.store(address, test.parameter(0), 8);
    builder.block_ends.return_values({builder.memory.load(bytecode_type::f64x4, address)});

    expect_without_slots(test, R"(

  block 0 (%0: f64):
    %1 = simd_constant f64x4 0
    %2 = simd_insert f64x4 %1, 1, %0
    return %2
)");
    EXPECT_EQ(test.program.simd_rows.rows, (std::vector<std::vector<uint8_t>>(1, std::vector<uint8_t>(32))));
}

//the other elements come from the value before the loop, so that a parameter is needed
TEST(slot_remover, element_of_a_simd_value_in_a_loop) {
    built_function test({.parameters = {bytecode_type::i32x4, bytecode_type::boolean, bytecode_type::i32}, .results = {bytecode_type::i32x4}});
    auto &builder = test.builder;
    const auto loop = builder.add_block();
    const auto end = builder.add_block();
    const auto address = builder.constants.slot_address(builder.add_slot(16, 16));
    builder.memory.store(address, test.parameter(0));
    builder.block_ends.jump(loop);
    builder.set_block(loop);
    builder.memory.store(address, test.parameter(2), 8);
    builder.block_ends.branch(test.parameter(1), {.block = loop, .arguments = {}}, {.block = end, .arguments = {}});
    builder.set_block(end);
    builder.block_ends.return_values({builder.memory.load(bytecode_type::i32x4, address)});

    expect_without_slots(test, R"(

  block 0 (%0: i32x4, %1: bool, %2: i32):
    jump block 1(%0)

  block 1 (%3: i32x4):
    %4 = simd_insert i32x4 %3, 2, %2
    branch %1, block 1(%4), block 2

  block 2:
    return %4
)");
}

TEST(slot_remover, element_of_a_simd_value_in_one_of_two_branches) {
    built_function test({.parameters = {bytecode_type::i32x4, bytecode_type::boolean, bytecode_type::i32}, .results = {bytecode_type::i32x4}});
    auto &builder = test.builder;
    const auto changed = builder.add_block();
    const auto end = builder.add_block();
    const auto address = builder.constants.slot_address(builder.add_slot(16, 16));
    builder.memory.store(address, test.parameter(0));
    builder.block_ends.branch(test.parameter(1), {.block = changed, .arguments = {}}, {.block = end, .arguments = {}});
    builder.set_block(changed);
    builder.memory.store(address, test.parameter(2));
    builder.block_ends.jump(end);
    builder.set_block(end);
    builder.block_ends.return_values({builder.memory.load(bytecode_type::i32x4, address)});

    expect_without_slots(test, R"(

  block 0 (%0: i32x4, %1: bool, %2: i32):
    branch %1, block 1, block 2(%0)

  block 1:
    %3 = simd_insert i32x4 %0, 0, %2
    jump block 2(%3)

  block 2 (%4: i32x4):
    return %4
)");
}

TEST(slot_remover, element_of_a_simd_value_in_a_block_without_a_path_to_it) {
    built_function test({.parameters = {bytecode_type::i32x4, bytecode_type::i32}, .results = {bytecode_type::i32x4}});
    auto &builder = test.builder;
    const auto unreachable = builder.add_block();
    const auto end = builder.add_block();
    const auto address = builder.constants.slot_address(builder.add_slot(16, 16));
    builder.memory.store(address, test.parameter(0));
    builder.block_ends.jump(end);
    builder.set_block(unreachable);
    builder.memory.store(address, builder.integers.add(builder.memory.load(bytecode_type::i32, address, 4), test.parameter(1)), 4);
    builder.block_ends.jump(end);
    builder.set_block(end);
    builder.block_ends.return_values({builder.memory.load(bytecode_type::i32x4, address)});

    expect_without_slots(test, R"(

  block 0 (%0: i32x4, %1: i32):
    jump block 2

  block 1:
    jump block 2

  block 2:
    return %0
)");
}

TEST(slot_remover, simd_value_with_an_index_that_is_not_known_stays) {
    built_function test({.parameters = {bytecode_type::i32x4, bytecode_type::i64, bytecode_type::i32}, .results = {bytecode_type::i32x4}});
    auto &builder = test.builder;
    const auto address = builder.constants.slot_address(builder.add_slot(16, 16));
    builder.memory.store(address, test.parameter(0));
    builder.memory.store(address, test.parameter(2), 4);
    builder.memory.store(builder.constants.element_address(address, test.parameter(1), 4), test.parameter(2));
    builder.block_ends.return_values({builder.memory.load(bytecode_type::i32x4, address)});

    const auto before = shade::bytecode_printer::print(test.program, shade::function_number{0});
    shade::slot_remover::run(test.program, test.function(), std::numeric_limits<size_t>::max());
    EXPECT_EQ(shade::bytecode_printer::print(test.program, shade::function_number{0}), before);
}
