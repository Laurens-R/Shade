//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "comparison_lowering.hpp"

#include <optional>
#include <variant>

#include <shared/bytecode/opcode.hpp>

#include "../../../backend_exception.hpp"
#include "../machine/comparison_kind.hpp"
#include "../machine/machine_constant.hpp"
#include "select_lowering.hpp"

namespace shade {
    namespace {
        using comparison_kind = std::variant<integer_comparison, float_comparison>;

        /// Empty if the instruction does not compare two values.
        std::optional<comparison_kind> find_kind(const opcode operation) {
            switch (operation) {
                case opcode::equal: return integer_comparison::equal;
                case opcode::not_equal: return integer_comparison::not_equal;
                case opcode::less_signed: return integer_comparison::less_signed;
                case opcode::less_equal_signed: return integer_comparison::less_equal_signed;
                case opcode::less_unsigned: return integer_comparison::less_unsigned;
                case opcode::less_equal_unsigned: return integer_comparison::less_equal_unsigned;
                case opcode::float_equal: return float_comparison::equal;
                case opcode::float_not_equal: return float_comparison::not_equal;
                case opcode::float_less: return float_comparison::less;
                case opcode::float_less_equal: return float_comparison::less_equal;
                default: return std::nullopt;
            }
        }

        /// Calls the function with the kind and both operands. The right one is a constant if it is known.
        void compare(lowering_context &context, const instruction &instruction, const auto &use_operands) {
            const auto kind = find_kind(instruction.operation);

            if (!kind) {
                throw backend_exception("The instruction belongs to another domain.");
            }

            const auto left = context.get_operand(instruction, 0);

            if (const auto *const float_kind = std::get_if<float_comparison>(&*kind)) {
                use_operands(*float_kind, left, context.get_operand(instruction, 1));
            } else if (const auto constant = context.find_constant(instruction, 1)) {
                use_operands(std::get<integer_comparison>(*kind), left, *constant);
            } else {
                use_operands(std::get<integer_comparison>(*kind), left, context.get_operand(instruction, 1));
            }
        }
    }

    void comparison_lowering::lower(lowering_context &context, const instruction &instruction) {
        if (instruction.operation == opcode::select) {
            select_lowering::lower(context, instruction);
            return;
        }

        const auto &comparisons = context.code.comparisons;
        const auto result = context.get_result(instruction);

        //this has one operand
        if (instruction.operation == opcode::logical_not) {
            comparisons.compare(integer_comparison::equal, result, context.get_operand(instruction, 0), machine_constant{0});
            return;
        }

        compare(context, instruction, [&](const auto kind, const machine_register left, const auto right) {
            comparisons.compare(kind, result, left, right);
        });
    }

    bool comparison_lowering::is_joined(const lowering_context &context, const instruction &instruction, const shade::instruction &next_instruction) {
        const bool can_join = next_instruction.operation == opcode::branch || next_instruction.operation == opcode::select;

        if (!can_join || !find_kind(instruction.operation) || context.function.get_operands(next_instruction)[0] != instruction.result) {
            return false;
        }

        //a block that comes earlier can use the result too, and is not in the number of uses anymore
        return context.uses.is_in_one_block(instruction.result) && context.uses.get_count(instruction.result) == 1;
    }

    void comparison_lowering::jump_if(lowering_context &context, const instruction &instruction, const machine_label target) {
        compare(context, instruction, [&](const auto kind, const machine_register left, const auto right) {
            context.code.comparisons.jump_if(kind, left, right, target);
        });
    }

    void comparison_lowering::select_if(lowering_context &context, const instruction &instruction, const value_selection &values) {
        compare(context, instruction, [&](const auto kind, const machine_register left, const auto right) {
            context.code.comparisons.select_if(kind, left, right, values);
        });
    }
} // shade
