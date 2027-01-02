//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "compared_check_remover.hpp"

#include <algorithm>

#include <shared/bytecode/block_targets.hpp>
#include <shared/bytecode/opcode.hpp>

#include "../branches/incoming_targets.hpp"

namespace shade {
    compared_check_remover::compared_check_remover(const bytecode_function &function, const register_definitions &definitions, const block_dominance &dominance) : p_function(function), p_definitions(definitions), p_dominance(dominance), p_incoming_counts(count_incoming_targets(function)), p_next_comparisons(function.blocks.size()) {
    }

    void compared_check_remover::start_block(const block_number block) {
        while (!p_comparisons.empty() && !p_dominance.dominates(p_comparisons.back().block, block)) {
            p_comparisons.pop_back();
        }

        if (const auto &comparison = p_next_comparisons[get_index(block)]) {
            p_comparisons.push_back(*comparison);
        }
    }

    void compared_check_remover::end_block(const block_number block) {
        const auto &branch = p_function.blocks[get_index(block)].instructions.back();

        if (branch.operation != opcode::branch) {
            return;
        }

        const auto *const comparison = p_definitions.get(p_function.get_operands(branch)[0]);
        const auto next_block = get_targets(p_function, branch)[0].block;

        if (comparison == nullptr || comparison->operation != opcode::less_unsigned || p_incoming_counts[get_index(next_block)] != 1) {
            return;
        }

        const auto operands = p_function.get_operands(*comparison);
        p_next_comparisons[get_index(next_block)] = {.index = operands[0], .length = operands[1], .block = next_block};
    }

    bool compared_check_remover::can_remove(const instruction &instruction) const {
        if (instruction.operation != opcode::check_bounds) {
            return false;
        }

        const auto operands = p_function.get_operands(instruction);

        return std::ranges::any_of(p_comparisons, [&](const known_comparison &comparison) {
            return comparison.index == operands[0] && comparison.length == operands[1];
        });
    }
} // shade
