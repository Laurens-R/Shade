//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <functional>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/register_definitions.hpp>
#include <compiler/frontend/optimize/variables/slot_uses.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/bytecode/runtime_function.hpp>
#include <shared/bytecode/simd_shape.hpp>
#include <tests/bytecode/built_function.hpp>

using shade::bytecode_type;
using shade::register_number;
using shade::slot_part;

namespace {
    /// Uses the address of a slot of 16 bytes, and gives its parts. The parameter 0 is an i64, and 1 an address.
    std::vector<slot_part> find_parts(const std::function<void(built_function &, register_number)> &use_slot) {
        built_function test({.parameters = {bytecode_type::i64, bytecode_type::address}});
        test.set_position();
        use_slot(test, test.builder.constants.slot_address(test.builder.add_slot(16, 8)));

        if (!test.builder.is_block_ended()) {
            test.builder.block_ends.return_values();
        }

        EXPECT_EQ(test.find_error(), "");
        const shade::register_definitions definitions(test.function());
        const shade::slot_uses uses(test.function(), definitions);
        const auto parts = uses.get_parts();

        return {parts.begin(), parts.end()};
    }
}

TEST(slot_uses, every_way_to_reach_a_part) {
    const auto parts = find_parts([](built_function &test, const register_number slot) {
        auto &builder = test.builder;
        const auto index = builder.constants.integer(bytecode_type::i64, 2);
        builder.memory.store(slot, test.parameter(0));
        builder.memory.load(bytecode_type::i32, slot, 12);
        builder.memory.load(bytecode_type::i32, builder.constants.offset_address(builder.constants.offset_address(slot, 4), 4));
        builder.memory.load(bytecode_type::i32, builder.constants.element_address(slot, index, 4));
        builder.memory.clear_memory(slot, builder.constants.integer(bytecode_type::i64, 16));
    });

    EXPECT_EQ(parts, (std::vector<slot_part>{{0, 0, bytecode_type::i64}, {0, 8, bytecode_type::i32}, {0, 12, bytecode_type::i32}}));
}

TEST(slot_uses, slot_that_something_else_can_reach) {
    const std::vector<std::function<void(built_function &, register_number)>> uses = {
        [](built_function &test, const register_number address) { test.builder.memory.store(test.parameter(1), address); },
        [](built_function &test, const register_number address) { test.builder.calls.call_runtime(shade::runtime_function::free_block, {address}); },
        [](built_function &test, const register_number address) { test.builder.memory.copy_memory(address, test.parameter(1), test.parameter(0)); },
        [](built_function &test, const register_number address) { test.builder.memory.copy_memory(test.parameter(1), address, test.parameter(0)); },
        [](built_function &test, const register_number address) { test.builder.memory.clear_memory(address, test.parameter(0)); },
        [](built_function &test, const register_number address) { test.builder.memory.load(bytecode_type::i8, test.builder.constants.element_address(address, test.parameter(0), 1)); },
        [](built_function &test, const register_number address) { test.builder.comparisons.equal(address, test.parameter(1)); },
        [](built_function &test, const register_number address) { test.builder.block_ends.jump(test.builder.add_block({bytecode_type::address}), {address}); test.builder.set_block(shade::block_number{1}); }
    };

    for (size_t index = 0; index < uses.size(); ++index) {
        SCOPED_TRACE(index);

        EXPECT_TRUE(find_parts([&](built_function &test, const register_number slot) {
            test.builder.memory.store(slot, test.parameter(0));
            uses[index](test, slot);
        }).empty());

        //also through another address
        EXPECT_TRUE(find_parts([&](built_function &test, const register_number slot) {
            test.builder.memory.store(slot, test.parameter(0));
            uses[index](test, test.builder.constants.offset_address(slot, 8));
        }).empty());
    }
}

TEST(slot_uses, parts_that_overlap) {
    //another type at the same place
    EXPECT_TRUE(find_parts([](built_function &test, const register_number slot) {
        test.builder.memory.store(slot, test.parameter(0));
        test.builder.memory.load(bytecode_type::f64, slot);
    }).empty());

    //half of another part
    EXPECT_TRUE(find_parts([](built_function &test, const register_number slot) {
        test.builder.memory.store(slot, test.parameter(0));
        test.builder.memory.load(bytecode_type::i32, slot, 4);
    }).empty());

    for (const uint64_t cleared_size : {4, 12}) {
        EXPECT_TRUE(find_parts([cleared_size](built_function &test, const register_number slot) {
            test.builder.memory.store(slot, test.parameter(0));
            test.builder.memory.store(slot, test.parameter(0), 8);
            test.builder.memory.clear_memory(slot, test.builder.constants.integer(bytecode_type::i64, cleared_size));
        }).empty());
    }
}

TEST(slot_uses, elements_of_a_simd_value) {
    for (const auto type : {bytecode_type::i8x16, bytecode_type::i16x8, bytecode_type::i32x4, bytecode_type::i64x2, bytecode_type::f32x4, bytecode_type::f64x2}) {
        const auto shape = shade::get_simd_shape(type);
        const size_t last_offset = shape.size - shade::get_size(shape.element);

        for (const uint64_t offset : {size_t{0}, last_offset}) {
            EXPECT_EQ(find_parts([&](built_function &test, const register_number slot) {
                test.builder.memory.load(shape.element, slot, offset);
                test.builder.memory.load(type, slot);
            }), (std::vector<slot_part>{{0, 0, type}}));
        }
    }

    //without a use of the complete value, each one is a part of its own
    EXPECT_EQ(find_parts([](built_function &test, const register_number slot) {
        test.builder.memory.load(bytecode_type::i32, slot, 4);
        test.builder.memory.load(bytecode_type::i32, slot, 12);
    }), (std::vector<slot_part>{{0, 4, bytecode_type::i32}, {0, 12, bytecode_type::i32}}));
}

TEST(slot_uses, other_places_in_a_simd_value) {
    const auto find_parts_with = [](const bytecode_type type, const uint64_t offset) {
        return find_parts([&](built_function &test, const register_number slot) {
            test.builder.memory.load(bytecode_type::i32x4, slot);
            test.builder.memory.load(type, slot, offset);
        });
    };

    EXPECT_TRUE(find_parts_with(bytecode_type::i32, 2).empty());
    EXPECT_TRUE(find_parts_with(bytecode_type::f32, 4).empty());
    EXPECT_TRUE(find_parts_with(bytecode_type::i16, 4).empty());
    EXPECT_TRUE(find_parts_with(bytecode_type::i64, 8).empty());
    EXPECT_TRUE(find_parts_with(bytecode_type::f32x4, 0).empty());

    EXPECT_TRUE(find_parts([](built_function &test, const register_number slot) {
        test.builder.memory.load(bytecode_type::i32x4, slot);
        test.builder.memory.clear_memory(slot, test.builder.constants.integer(bytecode_type::i64, 4));
    }).empty());

    //an index that is not known
    EXPECT_TRUE(find_parts([](built_function &test, const register_number slot) {
        test.builder.memory.load(bytecode_type::i32x4, slot);
        test.builder.memory.load(bytecode_type::i32, test.builder.constants.element_address(slot, test.parameter(0), 4));
    }).empty());
}

//this can only be in code after a check that always fails
TEST(slot_uses, place_outside_the_slot) {
    for (const uint64_t offset : {uint64_t{12}, uint64_t{16}, uint64_t{0} - 8}) {
        EXPECT_TRUE(find_parts([offset](built_function &test, const register_number slot) {
            test.builder.memory.store(slot, test.parameter(0));
            test.builder.memory.load(bytecode_type::i64, slot, offset);
        }).empty());
    }
}
