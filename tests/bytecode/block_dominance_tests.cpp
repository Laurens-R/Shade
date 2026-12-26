//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <vector>

#include <gtest/gtest.h>

#include <shared/bytecode/block_dominance.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>

#include "built_function.hpp"

using shade::block_dominance;
using shade::block_number;
using shade::bytecode_type;

namespace {
    /// A function with only the instructions that end the blocks. Each block has at most two others to continue with.
    struct function_with_blocks {
        built_function test{{.parameters = {bytecode_type::boolean}}};

        explicit function_with_blocks(const std::vector<std::vector<block_number>> &targets) {
            for (size_t index = 1; index < targets.size(); ++index) {
                test.builder.add_block();
            }

            for (size_t index = 0; index < targets.size(); ++index) {
                const auto &next_blocks = targets[index];
                test.builder.set_block(shade::create_number<block_number>(index));

                if (next_blocks.empty()) {
                    test.builder.block_ends.return_values();
                } else if (next_blocks.size() == 1) {
                    test.builder.block_ends.jump(next_blocks[0]);
                } else {
                    test.builder.block_ends.branch(test.parameter(0), {.block = next_blocks[0], .arguments = {}}, {.block = next_blocks[1], .arguments = {}});
                }
            }
        }
    };

    /// Checks every combination of two blocks. The dominators of each block are in the list, with the block itself.
    void expect_dominators(const std::vector<std::vector<block_number>> &targets, const std::vector<std::vector<block_number>> &dominators) {
        function_with_blocks blocks(targets);
        const block_dominance dominance(blocks.test.function());

        for (size_t block = 0; block < targets.size(); ++block) {
            for (size_t dominator = 0; dominator < targets.size(); ++dominator) {
                const auto is_expected = std::ranges::contains(dominators[block], shade::create_number<block_number>(dominator));

                EXPECT_EQ(dominance.dominates(shade::create_number<block_number>(dominator), shade::create_number<block_number>(block)), is_expected) << "dominator " << dominator << ", block " << block;
            }
        }
    }

    constexpr block_number first{0};
    constexpr block_number second{1};
    constexpr block_number third{2};
    constexpr block_number fourth{3};
    constexpr block_number fifth{4};
}

TEST(block_dominance, single_block) {
    expect_dominators({{}}, {{first}});
}

TEST(block_dominance, if_with_else) {
    expect_dominators({{second, third}, {fourth}, {fourth}, {}}, {{first}, {first, second}, {first, third}, {first, fourth}});
}

TEST(block_dominance, nested_if) {
    expect_dominators({{second, fifth}, {third, fourth}, {fourth}, {fifth}, {}}, {{first}, {first, second}, {first, second, third}, {first, second, fourth}, {first, fifth}});
}

TEST(block_dominance, loop) {
    expect_dominators({{second}, {third, fourth}, {second}, {}}, {{first}, {first, second}, {first, second, third}, {first, second, fourth}});
}

TEST(block_dominance, loop_with_two_entries) {
    expect_dominators({{second, third}, {third}, {second, fourth}, {}}, {{first}, {first, second}, {first, third}, {first, third, fourth}});
}

TEST(block_dominance, both_targets_are_the_same_block) {
    expect_dominators({{second, second}, {}}, {{first}, {first, second}});
}

TEST(block_dominance, order_of_the_blocks_does_not_matter) {
    expect_dominators({{fourth}, {}, {second}, {third}}, {{first}, {first, second, third, fourth}, {first, third, fourth}, {first, fourth}});
}

TEST(block_dominance, tree_order_has_dominated_blocks_directly_after_their_dominator) {
    //the if with else in a loop, and a block without a path to it
    function_with_blocks blocks({{second}, {third, fourth}, {fifth}, {fifth}, {second}, {second}});
    const auto ordered_blocks = block_dominance(blocks.test.function()).get_tree_ordered_blocks();

    ASSERT_EQ(ordered_blocks.size(), 5);
    EXPECT_EQ(ordered_blocks[0], first);
    EXPECT_EQ(ordered_blocks[1], second);

    function_with_blocks nested({{second, fifth}, {third, fourth}, {fourth}, {fifth}, {}});
    const block_dominance dominance(nested.test.function());
    const auto nested_blocks = dominance.get_tree_ordered_blocks();
    const auto start = std::ranges::find(nested_blocks, second);

    //the second block dominates two others
    ASSERT_GE(std::ranges::distance(start, nested_blocks.end()), 3);
    EXPECT_TRUE(dominance.dominates(second, *std::next(start, 1)));
    EXPECT_TRUE(dominance.dominates(second, *std::next(start, 2)));
}

TEST(block_dominance, closest_dominators) {
    function_with_blocks blocks({{second}, {third, fourth}, {fifth}, {fifth}, {}});
    const block_dominance dominance(blocks.test.function());
    const auto ordered_blocks = dominance.get_ordered_blocks();
    const auto dominators = dominance.get_immediate_dominators();

    for (size_t index = 1; index < ordered_blocks.size(); ++index) {
        EXPECT_EQ(ordered_blocks[dominators[index]], ordered_blocks[index] == second ? first : second);
    }
}

TEST(block_dominance, unreachable_blocks) {
    const std::vector<std::vector<block_number>> targets = {{second}, {}, {second, fourth}, {third}};
    function_with_blocks blocks(targets);
    const block_dominance dominance(blocks.test.function());

    EXPECT_TRUE(dominance.is_reachable(first));
    EXPECT_TRUE(dominance.is_reachable(second));
    EXPECT_FALSE(dominance.is_reachable(third));
    EXPECT_FALSE(dominance.is_reachable(fourth));

    //a jump from an unreachable block does not count as a path
    expect_dominators(targets, {{first}, {first, second}, {third}, {fourth}});
}

TEST(block_dominance, function_with_many_blocks) {
    constexpr size_t block_count = 100'000;
    std::vector<std::vector<block_number>> targets(block_count);

    for (size_t index = 0; index < block_count - 1; ++index) {
        targets[index] = {shade::create_number<block_number>(index + 1)};
    }

    function_with_blocks blocks(targets);
    const block_dominance dominance(blocks.test.function());
    const auto last = shade::create_number<block_number>(block_count - 1);

    EXPECT_TRUE(dominance.is_reachable(last));
    EXPECT_TRUE(dominance.dominates(first, last));
    EXPECT_FALSE(dominance.dominates(last, first));
}
