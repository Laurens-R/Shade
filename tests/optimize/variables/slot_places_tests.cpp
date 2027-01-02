//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/register_definitions.hpp>
#include <compiler/frontend/optimize/variables/slot_places.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <tests/bytecode/built_function.hpp>

using shade::bytecode_type;
using shade::slot_range;

TEST(slot_places, distances_are_added) {
    built_function test({.parameters = {bytecode_type::i64, bytecode_type::address}});
    auto &builder = test.builder;
    builder.add_slot(8, 8);
    const auto slot = builder.constants.slot_address(builder.add_slot(32, 8));
    const auto field = builder.constants.offset_address(slot, 4);
    const auto element = builder.constants.element_address(field, builder.constants.integer(bytecode_type::i64, 2), 8);
    const auto unknown_element = builder.constants.element_address(slot, test.parameter(0), 8);
    builder.block_ends.return_values();

    const shade::register_definitions definitions(test.function());
    const shade::slot_places places(test.function(), definitions);

    EXPECT_EQ(places.find(slot, 0, 8), (slot_range{1, 0, 8}));
    EXPECT_EQ(places.find(element, 1, 2), (slot_range{1, 21, 2}));
    EXPECT_EQ(places.find(unknown_element, 0, 8), std::nullopt);
    EXPECT_EQ(places.find(test.parameter(1), 0, 8), std::nullopt);
}

TEST(slot_places, place_outside_the_slot) {
    built_function test;
    test.builder.add_slot(16, 8);
    test.builder.block_ends.return_values();

    const shade::register_definitions definitions(test.function());
    const shade::slot_places places(test.function(), definitions);

    EXPECT_TRUE(places.is_inside_slot({0, 8, 8}));
    EXPECT_TRUE(places.is_inside_slot({0, 16, 0}));
    EXPECT_FALSE(places.is_inside_slot({0, 12, 8}));
    EXPECT_FALSE(places.is_inside_slot({0, 0, 17}));
    EXPECT_FALSE(places.is_inside_slot({0, ~uint64_t{0}, 8}));
}

TEST(slot_places, copies_only_count_if_they_are_not_allowed) {
    built_function test({.parameters = {bytecode_type::i64, bytecode_type::address}});
    auto &builder = test.builder;
    const auto copied = builder.constants.slot_address(builder.add_slot(16, 8));
    const auto copied_with_unknown_size = builder.constants.slot_address(builder.add_slot(16, 8));
    const auto stored = builder.constants.slot_address(builder.add_slot(16, 8));
    builder.constants.slot_address(builder.add_slot(16, 8));
    builder.memory.copy_memory(copied, test.parameter(1), builder.constants.integer(bytecode_type::i64, 16));
    builder.memory.copy_memory(test.parameter(1), copied_with_unknown_size, test.parameter(0));
    builder.memory.store(test.parameter(1), stored);
    builder.block_ends.return_values();

    const shade::register_definitions definitions(test.function());
    const shade::slot_places places(test.function(), definitions);

    EXPECT_EQ(places.find_separate_slots(true), (std::vector{true, false, false, true}));
    EXPECT_EQ(places.find_separate_slots(false), (std::vector{false, false, false, true}));
}
