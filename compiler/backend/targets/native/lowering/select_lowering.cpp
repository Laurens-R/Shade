//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "select_lowering.hpp"

#include "../machine/value_selection.hpp"
#include "comparison_lowering.hpp"

namespace shade {
    void select_lowering::lower(lowering_context &context, const instruction &instruction) {
        const value_selection values = {.result = context.get_result(instruction), .if_true = context.get_operand(instruction, 1), .if_false = context.get_operand(instruction, 2)};

        if (context.joined_comparison != nullptr) {
            comparison_lowering::select_if(context, *context.joined_comparison, values);
        } else {
            context.code.comparisons.select(context.get_operand(instruction, 0), values);
        }
    }
} // shade
