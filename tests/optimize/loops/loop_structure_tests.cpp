//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include <cstddef>
#include <limits>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/loops/loop_structure.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <tests/bytecode/built_function.hpp>
#include <tests/optimize/loops/built_loop.hpp>
#include <tests/optimize/optimized_function.hpp>

using shade::block_number;
using shade::bytecode_type;
using shade::loop_structure;

namespace {
    constexpr size_t enough_room = std::numeric_limits<size_t>::max();
}

TEST(loop_structure, function_without_a_loop) {
    built_function test;
    const auto next = test.builder.add_block();
    test.builder.block_ends.jump(next);
    test.builder.set_block(next);
    test.builder.block_ends.return_values();

    EXPECT_FALSE(loop_structure::can_have_loops(test.function()));
    EXPECT_TRUE(loop_structure(test.function(), enough_room).get_loops().empty());
}

TEST(loop_structure, loops_inside_and_after_each_other) {
    built_function test({.parameters = {bytecode_type::i32, bytecode_type::i32}});
    const loop_header header = {.start = test.parameter(0), .limit = test.parameter(1)};
    //blocks 1, 2 and 3, with 4, 5 and 6 inside it, and 7, 8 and 9 after it
    add_loop(test.builder, header, [&](shade::register_number) { add_loop(test.builder, header, [](shade::register_number) {}); });
    add_loop(test.builder, header, [](shade::register_number) {});
    test.builder.block_ends.return_values();

    ASSERT_TRUE(loop_structure::can_have_loops(test.function()));
    const loop_structure structure(test.function(), enough_room);
    const auto loops = structure.get_loops();
    ASSERT_EQ(loops.size(), 3);

    for (size_t index = 0; index < loops.size(); ++index) {
        const auto first_block = get_index(loops[index].first_block);
        ASSERT_TRUE(loops[index].entering_block);

        if (first_block == 1) {
            EXPECT_EQ(loops[index].blocks.size(), 5);
            EXPECT_EQ(*loops[index].entering_block, block_number{0});
            EXPECT_FALSE(loops[index].outer_loop);
            EXPECT_TRUE(structure.contains(index, block_number{5}));
            EXPECT_FALSE(structure.contains(index, block_number{3}));
            EXPECT_FALSE(structure.contains(index, block_number{8}));
        } else if (first_block == 4) {
            EXPECT_EQ(loops[index].blocks, (std::vector{block_number{4}, block_number{5}}));
            EXPECT_EQ(*loops[index].entering_block, block_number{2});
            ASSERT_TRUE(loops[index].outer_loop);
            //the inner loop comes first
            EXPECT_GT(*loops[index].outer_loop, index);
            EXPECT_EQ(loops[*loops[index].outer_loop].first_block, block_number{1});
        } else {
            EXPECT_EQ(first_block, 7);
            EXPECT_FALSE(loops[index].outer_loop);
        }
    }
}

TEST(loop_structure, two_blocks_that_go_back_are_one_loop) {
    built_function test({.parameters = {bytecode_type::boolean}});
    auto &builder = test.builder;
    const auto first = builder.add_block();
    const auto left = builder.add_block();
    const auto right = builder.add_block();
    builder.block_ends.jump(first);
    builder.set_block(first);
    builder.block_ends.branch(test.parameter(0), {left}, {right});
    builder.set_block(left);
    builder.block_ends.jump(first);
    builder.set_block(right);
    builder.block_ends.jump(first);

    const loop_structure structure(test.function(), enough_room);
    ASSERT_EQ(structure.get_loops().size(), 1);
    EXPECT_EQ(structure.get_loops()[0].returning_blocks.size(), 2);
    EXPECT_EQ(structure.get_loops()[0].blocks.size(), 3);
}

namespace {
    /// Both sides of a `branch` enter a loop without an end, with another value.
    void add_loop_with_two_entries(built_function &test) {
        auto &builder = test.builder;
        const auto first = builder.add_block({bytecode_type::i32});
        builder.block_ends.branch(test.parameter(0), {first, {test.parameter(1)}}, {first, {test.parameter(2)}});
        builder.set_block(first);
        builder.block_ends.jump(first, {builder.get_parameter(first, 0)});
    }
}

TEST(loop_structure, several_entries_get_a_block_in_between) {
    built_function test({.parameters = {bytecode_type::boolean, bytecode_type::i32, bytecode_type::i32}});
    add_loop_with_two_entries(test);

    expect_optimized(test.program, [](shade::bytecode_function &function) {
        const loop_structure structure(function, enough_room);
        EXPECT_EQ(structure.get_loops()[0].entering_block, block_number{1});
    }, R"(

  block 0 (%0: bool, %1: i32, %2: i32):
    branch %0, block 1(%1), block 1(%2)

  block 1 (%3: i32):
    jump block 2(%3)

  block 2 (%4: i32):
    jump block 2(%4)
)");
}

TEST(loop_structure, no_block_is_added_without_room) {
    for (const size_t room : {1, 2}) {
        built_function test({.parameters = {bytecode_type::boolean, bytecode_type::i32, bytecode_type::i32}});
        add_loop_with_two_entries(test);

        //a `jump` and one argument
        const loop_structure structure(test.function(), room);
        EXPECT_EQ(structure.get_loops()[0].entering_block.has_value(), room == 2);
        EXPECT_EQ(test.function().blocks.size(), room == 2 ? 3 : 2);
    }
}

TEST(loop_structure, block_without_a_path_to_it_is_in_no_loop) {
    built_function test({.parameters = {bytecode_type::i32}});
    add_loop(test.builder, {.start = test.parameter(0), .limit = test.parameter(0)}, [](shade::register_number) {});
    test.builder.block_ends.return_values();
    const auto unreachable = test.builder.add_block();
    test.builder.set_block(unreachable);
    test.builder.block_ends.jump(unreachable);

    const loop_structure structure(test.function(), enough_room);
    EXPECT_EQ(structure.get_loops().size(), 1);
    EXPECT_FALSE(structure.find_innermost_loop(unreachable));
}
