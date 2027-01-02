//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include <cstdint>
#include <functional>
#include <optional>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/memory_places.hpp>
#include <compiler/frontend/optimize/register_definitions.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <tests/bytecode/built_function.hpp>

using shade::bytecode_type;
using shade::memory_place;
using shade::register_number;

namespace {
    const shade::function_signature two_addresses = {.parameters = {bytecode_type::address, bytecode_type::address, bytecode_type::i64}};

    using address_creator = std::function<register_number(built_function &)>;

    /// Whether 8 bytes at the first address can overlap with a number of bytes at the second one. The answer must not depend on their order.
    bool can_overlap(const address_creator &create_first, const address_creator &create_second, const uint64_t second_size = 8) {
        built_function test(two_addresses);
        const auto size = test.builder.constants.integer(bytecode_type::i64, second_size);
        const auto first_address = create_first(test);
        const auto second_address = create_second(test);
        test.builder.memory.store(first_address, test.parameter(2));
        const auto first_store = test.last_instruction();
        test.builder.memory.clear_memory(second_address, size);
        const auto second_clear = test.last_instruction();

        const shade::register_definitions definitions(test.function());
        const shade::memory_places places(test.function(), definitions);
        const auto first = places.get_written_place(first_store);
        const auto second = places.get_written_place(second_clear);
        EXPECT_EQ(places.can_overlap(first, second), places.can_overlap(second, first));

        return places.can_overlap(first, second);
    }

    register_number get_parameter(const built_function &test) {
        return test.parameter(0);
    }

    register_number get_other_parameter(const built_function &test) {
        return test.parameter(1);
    }

    register_number create_slot(built_function &test) {
        return test.builder.constants.slot_address(test.builder.add_slot(64, 8));
    }

    /// An address at a distance from the first parameter.
    address_creator create_distance(const uint64_t distance) {
        return [distance](built_function &test) {
            return test.builder.constants.offset_address(test.parameter(0), distance);
        };
    }

    register_number create_element(built_function &test) {
        return test.builder.constants.element_address(test.parameter(0), test.parameter(2), 8);
    }
}

TEST(memory_places, same_address) {
    EXPECT_TRUE(can_overlap(get_parameter, get_parameter));
    EXPECT_TRUE(can_overlap(get_parameter, create_distance(0)));
}

TEST(memory_places, distances_after_each_other) {
    EXPECT_TRUE(can_overlap(get_parameter, create_distance(7)));
    EXPECT_FALSE(can_overlap(get_parameter, create_distance(8)));
    EXPECT_FALSE(can_overlap(create_distance(8), create_distance(16)));
    EXPECT_TRUE(can_overlap(create_distance(8), create_distance(0), 9));
    EXPECT_FALSE(can_overlap(create_distance(8), create_distance(0), 8));
}

TEST(memory_places, distance_before_the_start) {
    const auto before = create_distance(uint64_t{0} - 8);

    EXPECT_FALSE(can_overlap(get_parameter, before, 8));
    EXPECT_TRUE(can_overlap(get_parameter, before, 9));
}

TEST(memory_places, element_with_an_unknown_index) {
    //it can be anywhere in the same memory
    EXPECT_TRUE(can_overlap(get_parameter, create_element));
    EXPECT_TRUE(can_overlap(create_distance(1000), create_element));
    EXPECT_TRUE(can_overlap(create_element, create_element));
    EXPECT_FALSE(can_overlap(create_slot, [](built_function &test) { return test.builder.constants.element_address(create_slot(test), test.parameter(2), 8); }));
}

TEST(memory_places, other_memory) {
    EXPECT_FALSE(can_overlap(create_slot, create_slot));
    EXPECT_TRUE(can_overlap(create_slot, get_parameter));
    EXPECT_TRUE(can_overlap(get_parameter, get_other_parameter));

    //the same slot through another register
    EXPECT_TRUE(can_overlap(create_slot, [](built_function &test) { return test.builder.constants.slot_address(shade::slot_number{0}); }));
}

TEST(memory_places, read_and_written_place) {
    built_function test(two_addresses);
    auto &builder = test.builder;
    const auto element = builder.constants.element_address(builder.constants.offset_address(test.parameter(0), 4), test.parameter(2), 16);
    const auto address = builder.constants.offset_address(builder.constants.offset_address(element, 8), 2);
    const auto size = builder.constants.integer(bytecode_type::i64, 24);
    builder.memory.load(bytecode_type::i32x4, address, 32);
    const auto load = test.last_instruction();
    builder.memory.store(address, test.parameter(2), 1);
    const auto store = test.last_instruction();
    builder.memory.copy_memory(test.parameter(1), address, size);
    const auto copy = test.last_instruction();
    builder.memory.copy_memory(test.parameter(1), address, test.parameter(2));
    const auto copy_with_unknown_size = test.last_instruction();

    const shade::register_definitions definitions(test.function());
    const shade::memory_places places(test.function(), definitions);

    const auto expect_element = [&](const memory_place &place, const uint64_t offset, const std::optional<uint64_t> place_size) {
        EXPECT_EQ(place.base, test.parameter(0));
        EXPECT_EQ(place.start, element);
        EXPECT_EQ(place.address, address);
        EXPECT_EQ(place.offset, offset);
        EXPECT_EQ(place.size, place_size);
        EXPECT_FALSE(place.has_known_distance());
    };

    expect_element(places.get_read_place(load), 42, 16);
    expect_element(places.get_written_place(store), 11, 8);
    expect_element(places.get_read_place(copy), 10, 24);
    expect_element(places.get_read_place(copy_with_unknown_size), 10, std::nullopt);

    const auto target = places.get_written_place(copy);
    EXPECT_EQ(target.base, test.parameter(1));
    EXPECT_TRUE(target.has_known_distance());
    EXPECT_EQ(target.size, 24);
    //without a known size, it can overlap with everything in the same memory
    EXPECT_TRUE(places.can_overlap(target, places.get_written_place(copy_with_unknown_size)));
}
