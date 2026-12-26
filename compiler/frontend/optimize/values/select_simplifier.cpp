//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "select_simplifier.hpp"

namespace shade {
    bool select_simplifier::simplify(value_context &context, const instruction &instruction) {
        const auto operands = context.get_operands(instruction);
        const auto condition = context.find_constant(operands[0]);

        if (!condition && operands[1] != operands[2]) {
            return false;
        }

        context.replace_result(instruction, condition.value_or(1) != 0 ? operands[1] : operands[2]);

        return true;
    }
} // shade
