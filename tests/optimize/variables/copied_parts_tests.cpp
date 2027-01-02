//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include <cstddef>
#include <cstdint>
#include <functional>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/register_definitions.hpp>
#include <compiler/frontend/optimize/variables/copied_parts.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/function_builder.hpp>
#include <shared/bytecode/runtime_function.hpp>
#include <shared/limits.hpp>
#include <tests/bytecode/built_function.hpp>

using shade::bytecode_type;
using shade::copied_part;
using shade::register_number;

namespace {
    using part_list = std::vector<copied_part>;

    /// Parameter 0 is an i64, and 1 and 2 are addresses of other memory.
    class copying_function {
        private:
            built_function p_test{{.parameters = {bytecode_type::i64, bytecode_type::address, bytecode_type::address}}};

        public:
            shade::function_builder &builder = p_test.builder;
            register_number number = p_test.parameter(0);
            register_number memory = p_test.parameter(1);
            register_number other_memory = p_test.parameter(2);

            copying_function() {
                p_test.set_position();
            }

            register_number add_slot(const size_t size) {
                return builder.constants.slot_address(builder.add_slot(size, 8));
            }

            register_number add_number(const uint64_t value) {
                return builder.constants.integer(bytecode_type::i64, value);
            }

            void copy(const register_number target, const register_number source, const uint64_t size) {
                builder.memory.copy_memory(target, source, add_number(size));
            }

            /// The parts of all copies that are divided, in the order of the code.
            std::vector<part_list> find_parts() {
                if (!builder.is_block_ended()) {
                    builder.block_ends.return_values();
                }

                EXPECT_EQ(p_test.find_error(), "");
                const shade::register_definitions definitions(p_test.function());
                const shade::copied_parts parts(p_test.function(), definitions);
                std::vector<part_list> result;

                for (const auto &copy : parts.get_copies()) {
                    result.push_back(copy.parts);
                }

                return result;
            }
    };

    const part_list two_integers = {{0, bytecode_type::i64}, {8, bytecode_type::i64}};
}

TEST(copied_parts, slot_with_a_load_and_a_store) {
    copying_function test;
    const auto slot = test.add_slot(16);
    test.copy(slot, test.memory, 16);
    test.builder.memory.store(slot, test.builder.memory.load(bytecode_type::i64, slot, 8));
    test.copy(test.memory, slot, 16);

    EXPECT_EQ(test.find_parts(), (std::vector{two_integers, two_integers}));
}

TEST(copied_parts, copy_of_a_part_of_the_slot) {
    copying_function test;
    const auto slot = test.add_slot(24);
    test.copy(test.builder.constants.offset_address(slot, 8), test.memory, 8);
    test.builder.memory.load(bytecode_type::i32, slot, 8);

    EXPECT_EQ(test.find_parts(), (std::vector<part_list>{{{0, bytecode_type::i32}, {4, bytecode_type::i32}}}));
}

//only a field of one byte is used. The type and place of what follows are not known, so it is divided without them.
TEST(copied_parts, bytes_that_are_never_used) {
    copying_function test;
    const auto slot = test.add_slot(16);
    test.copy(slot, test.memory, 16);
    test.builder.memory.load(bytecode_type::i8, slot);

    EXPECT_EQ(test.find_parts(), (std::vector<part_list>{{{0, bytecode_type::i8}, {1, bytecode_type::i64}, {9, bytecode_type::i32}, {13, bytecode_type::i16}, {15, bytecode_type::i8}}}));
}

TEST(copied_parts, struct_in_a_struct) {
    copying_function test;
    const auto outer = test.add_slot(24);
    const auto inner = test.add_slot(16);
    test.copy(outer, test.memory, 24);
    test.copy(inner, test.builder.constants.offset_address(outer, 8), 16);
    test.builder.memory.load(bytecode_type::f64, inner, 8);

    EXPECT_EQ(test.find_parts(), (std::vector<part_list>{{{0, bytecode_type::i64}, {8, bytecode_type::i64}, {16, bytecode_type::f64}}, {{0, bytecode_type::i64}, {8, bytecode_type::f64}}}));
}

//only the last slot uses a field
TEST(copied_parts, slots_that_are_connected) {
    copying_function test;
    const auto first = test.add_slot(8);
    const auto second = test.add_slot(8);
    const auto third = test.add_slot(8);
    test.copy(first, test.memory, 8);
    test.copy(second, first, 8);
    test.copy(third, second, 8);
    test.builder.memory.load(bytecode_type::f32, third, 4);

    const part_list parts = {{0, bytecode_type::i32}, {4, bytecode_type::f32}};
    EXPECT_EQ(test.find_parts(), (std::vector{parts, parts, parts}));
}

TEST(copied_parts, circle_of_copies_in_a_loop) {
    copying_function test;
    const auto first = test.add_slot(16);
    const auto second = test.add_slot(16);
    const auto loop = test.builder.add_block();
    test.copy(first, test.memory, 16);
    test.builder.block_ends.jump(loop);
    test.builder.set_block(loop);
    test.copy(second, first, 16);
    test.copy(first, second, 16);
    test.builder.memory.store(first, test.number);
    test.builder.block_ends.jump(loop);

    EXPECT_EQ(test.find_parts(), (std::vector{two_integers, two_integers, two_integers}));
}

TEST(copied_parts, simd_value_of_which_an_element_is_used_in_another_slot) {
    copying_function test;
    const auto first = test.add_slot(16);
    const auto second = test.add_slot(16);
    test.builder.memory.store(first, test.builder.memory.load(bytecode_type::f32x4, test.memory));
    test.copy(second, first, 16);
    test.builder.memory.load(bytecode_type::f32, second, 4);

    EXPECT_EQ(test.find_parts(), (std::vector<part_list>{{{0, bytecode_type::f32x4}}}));
}

TEST(copied_parts, parts_that_overlap) {
    copying_function test;
    const auto slot = test.add_slot(16);
    test.copy(slot, test.memory, 16);
    test.builder.memory.load(bytecode_type::i64, slot);
    test.builder.memory.load(bytecode_type::i32, slot, 4);

    EXPECT_TRUE(test.find_parts().empty());
}

TEST(copied_parts, other_type_at_the_same_place) {
    copying_function test;
    const auto slot = test.add_slot(8);
    test.copy(slot, test.memory, 8);
    test.builder.memory.load(bytecode_type::i64, slot);
    test.builder.memory.load(bytecode_type::f64, slot);

    EXPECT_TRUE(test.find_parts().empty());
}

TEST(copied_parts, copy_that_ends_inside_a_part) {
    copying_function test;
    const auto slot = test.add_slot(16);
    test.copy(slot, test.memory, 12);
    test.builder.memory.load(bytecode_type::i64, slot, 8);

    EXPECT_TRUE(test.find_parts().empty());
}

TEST(copied_parts, clearing_that_ends_inside_a_part) {
    copying_function test;
    const auto slot = test.add_slot(16);
    test.copy(slot, test.memory, 16);
    test.builder.memory.clear_memory(slot, test.add_number(4));
    test.builder.memory.load(bytecode_type::i64, slot);

    EXPECT_TRUE(test.find_parts().empty());
}

TEST(copied_parts, largest_number_of_parts) {
    const auto find_parts = [](const size_t count) {
        copying_function test;
        const auto slot = test.add_slot(count);
        test.copy(slot, test.memory, count);

        for (size_t offset = 0; offset < count; ++offset) {
            test.builder.memory.load(bytecode_type::i8, slot, offset);
        }

        return test.find_parts();
    };

    const auto parts = find_parts(shade::limits::maximum_copied_parts);
    ASSERT_EQ(parts.size(), 1);
    EXPECT_EQ(parts[0].size(), shade::limits::maximum_copied_parts);
    EXPECT_TRUE(find_parts(shade::limits::maximum_copied_parts + 1).empty());
}

TEST(copied_parts, both_sides_in_the_same_slot) {
    copying_function test;
    const auto slot = test.add_slot(16);
    test.copy(slot, test.builder.constants.offset_address(slot, 8), 8);
    test.builder.memory.load(bytecode_type::i64, slot);

    EXPECT_TRUE(test.find_parts().empty());
}

TEST(copied_parts, struct_that_is_only_copied) {
    copying_function test;
    const auto slot = test.add_slot(16);
    test.copy(slot, test.memory, 16);
    test.copy(test.memory, test.other_memory, 16);
    test.copy(test.other_memory, slot, 16);

    EXPECT_TRUE(test.find_parts().empty());
}

//the first slot stays, and the copies after it are still divided for the other two
TEST(copied_parts, slot_that_stays_next_to_others) {
    copying_function test;
    const auto first = test.add_slot(16);
    const auto second = test.add_slot(16);
    const auto third = test.add_slot(16);
    test.copy(first, test.memory, 16);
    test.builder.memory.store(test.memory, first);
    test.copy(second, first, 16);
    test.copy(third, second, 16);
    test.builder.memory.load(bytecode_type::i64, third);

    EXPECT_EQ(test.find_parts(), (std::vector{two_integers, two_integers}));
}

//the parts of the first slot overlap, which must not change the parts of the second one
TEST(copied_parts, parts_of_a_slot_that_stays) {
    copying_function test;
    const auto first = test.add_slot(16);
    const auto second = test.add_slot(16);
    test.builder.memory.load(bytecode_type::i32, first, 8);
    test.builder.memory.load(bytecode_type::i64, first, 4);
    test.copy(second, first, 16);
    test.builder.memory.load(bytecode_type::i64, second);

    EXPECT_EQ(test.find_parts(), (std::vector<part_list>{two_integers}));
}

TEST(copied_parts, slots_that_something_else_can_reach) {
    const std::vector<std::function<void(copying_function &, register_number)>> uses = {
        [](copying_function &test, const register_number slot) { test.builder.memory.store(test.memory, slot); },
        [](copying_function &test, const register_number slot) { test.builder.calls.call_runtime(shade::runtime_function::free_block, {slot}); },
        [](copying_function &test, const register_number slot) { test.builder.memory.load(bytecode_type::i64, test.builder.constants.element_address(slot, test.number, 8)); },
        [](copying_function &test, const register_number slot) { test.builder.memory.copy_memory(test.memory, slot, test.number); },
        [](copying_function &test, const register_number slot) { test.copy(test.memory, test.builder.constants.offset_address(slot, 8), 16); },
        [](copying_function &test, const register_number slot) { test.builder.memory.load(bytecode_type::i64, slot, 12); },
        [](copying_function &test, const register_number slot) {
            const auto next = test.builder.add_block({bytecode_type::address});
            test.builder.block_ends.jump(next, {slot});
            test.builder.set_block(next);
        }
    };

    for (size_t index = 0; index < uses.size(); ++index) {
        copying_function test;
        const auto slot = test.add_slot(16);
        test.copy(slot, test.memory, 16);
        test.builder.memory.load(bytecode_type::i64, slot);
        uses[index](test, slot);

        EXPECT_TRUE(test.find_parts().empty()) << "use " << index;
    }
}
