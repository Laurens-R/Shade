//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/register_definitions.hpp>
#include <compiler/frontend/optimize/variables/joined_parts.hpp>
#include <compiler/frontend/optimize/variables/slot_uses.hpp>
#include <shared/bytecode/block_dominance.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <tests/bytecode/built_function.hpp>

using shade::block_number;
using shade::bytecode_type;

namespace {
    /// A function with one slot, and with a jump or branch at the end of each block. The last ones return.
    struct function_with_slot {
        built_function test{{.parameters = {bytecode_type::boolean, bytecode_type::i32}}};
        shade::register_number address = test.builder.constants.slot_address(test.builder.add_slot(4, 4));

        /// The first list has the blocks that each block continues with.
        function_with_slot(const std::vector<std::vector<block_number>> &targets, const std::vector<block_number> &writing_blocks, const std::vector<block_number> &reading_blocks) {
            for (size_t index = 1; index < targets.size(); ++index) {
                test.builder.add_block();
            }

            for (const auto block : reading_blocks) {
                test.builder.set_block(block);
                test.builder.memory.load(bytecode_type::i32, address);
            }

            for (const auto block : writing_blocks) {
                test.builder.set_block(block);
                test.builder.memory.store(address, test.parameter(1));
            }

            for (size_t index = 0; index < targets.size(); ++index) {
                test.builder.set_block(shade::create_number<block_number>(index));

                if (targets[index].empty()) {
                    test.builder.block_ends.return_values();
                } else if (targets[index].size() == 1) {
                    test.builder.block_ends.jump(targets[index][0]);
                } else {
                    test.builder.block_ends.branch(test.parameter(0), {.block = targets[index][0], .arguments = {}}, {.block = targets[index][1], .arguments = {}});
                }
            }
        }

        /// The blocks that get a parameter.
        std::vector<block_number> find_blocks() {
            EXPECT_EQ(test.find_error(), "");
            const shade::register_definitions definitions(test.function());
            const shade::slot_uses uses(test.function(), definitions);
            const shade::block_dominance dominance(test.function());
            const shade::joined_parts joined(test.function(), dominance, uses);
            std::vector<block_number> blocks;

            for (size_t index = 0; index < test.function().blocks.size(); ++index) {
                if (const auto block = shade::create_number<block_number>(index); !joined.get_parameters(block).empty()) {
                    blocks.push_back(block);
                }
            }

            return blocks;
        }
    };

    constexpr block_number a{0};
    constexpr block_number b{1};
    constexpr block_number c{2};
    constexpr block_number d{3};
    constexpr block_number e{4};
}

TEST(joined_parts, if_with_two_values) {
    const std::vector<std::vector<block_number>> targets = {{b, c}, {d}, {d}, {}};

    EXPECT_EQ(function_with_slot(targets, {b, c}, {d}).find_blocks(), (std::vector{d}));
    EXPECT_EQ(function_with_slot(targets, {a, c}, {d}).find_blocks(), (std::vector{d}));
    //only one path has a value
    EXPECT_EQ(function_with_slot(targets, {b}, {d}).find_blocks(), (std::vector{d}));
}

TEST(joined_parts, one_value_or_no_use_afterwards) {
    const std::vector<std::vector<block_number>> targets = {{b, c}, {d}, {d}, {}};

    EXPECT_TRUE(function_with_slot(targets, {a}, {b, d}).find_blocks().empty());
    EXPECT_TRUE(function_with_slot(targets, {a, b, c}, {}).find_blocks().empty());
}

TEST(joined_parts, loop) {
    //block b is the condition, and c the body
    const std::vector<std::vector<block_number>> targets = {{b}, {c, d}, {b}, {}};

    EXPECT_EQ(function_with_slot(targets, {a, c}, {d}).find_blocks(), (std::vector{b}));
    EXPECT_TRUE(function_with_slot(targets, {a}, {c, d}).find_blocks().empty());
}

//the parameter of d is a new value, which meets that of a in e
TEST(joined_parts, parameter_that_meets_another_value) {
    const std::vector<std::vector<block_number>> targets = {{b, e}, {c, d}, {d}, {e}, {}};

    EXPECT_EQ(function_with_slot(targets, {a, c}, {e}).find_blocks(), (std::vector{d, e}));
}
