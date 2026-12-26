//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "block_end_lowering.hpp"

#include <span>
#include <vector>

#include <shared/bytecode/block_targets.hpp>
#include <shared/bytecode/opcode.hpp>

#include "../../../backend_exception.hpp"
#include "../leave_reason.hpp"
#include "argument_copier.hpp"
#include "comparison_lowering.hpp"

namespace shade {
    namespace {
        std::vector<machine_register> get_registers(lowering_context &context, const std::span<const register_number> numbers) {
            std::vector<machine_register> registers;

            for (const auto number : numbers) {
                registers.push_back(context.get_register(number));
            }

            return registers;
        }

        /// Gives the parameters of the block their values.
        void copy_arguments(lowering_context &context, const block_target &target) {
            const auto &parameters = context.function.blocks[get_index(target.block)].parameters;

            argument_copier::copy(context.code, get_registers(context, parameters), get_registers(context, context.function.get_arguments(target)));
        }

        /// For the last code of a block.
        void continue_with(lowering_context &context, const block_target &target) {
            copy_arguments(context, target);

            if (target.block != context.next_block) {
                context.code.control.jump(context.blocks[get_index(target.block)]);
            }
        }

        void jump_if_true(lowering_context &context, const instruction &instruction, const machine_label target) {
            if (context.joined_comparison != nullptr) {
                comparison_lowering::jump_if(context, *context.joined_comparison, target);
            } else {
                context.code.control.jump_if_true(context.get_operand(instruction, 0), target);
            }
        }

        void lower_branch(lowering_context &context, const instruction &instruction) {
            const auto targets = get_targets(context.function, instruction);
            const auto &control = context.code.control;

            if (targets[0].argument_count == 0) {
                jump_if_true(context, instruction, context.blocks[get_index(targets[0].block)]);
                continue_with(context, targets[1]);
                return;
            }

            //the arguments can only be copied after the choice, because the other block does not expect them
            const auto if_true = control.create_label();
            jump_if_true(context, instruction, if_true);
            copy_arguments(context, targets[1]);
            control.jump(context.blocks[get_index(targets[1].block)]);
            context.forget_known_values();
            control.place_label(if_true);
            continue_with(context, targets[0]);
        }
    }

    const instruction *block_end_lowering::find_joined_comparison(const lowering_context &context, const bytecode_block &block) {
        const auto &instructions = block.instructions;

        if (instructions.size() < 2 || instructions.back().operation != opcode::branch) {
            return nullptr;
        }

        const auto &comparison = instructions[instructions.size() - 2];
        const bool is_condition = comparison_lowering::can_jump(comparison.operation) && comparison.result == context.function.get_operands(instructions.back())[0];

        //a block that comes earlier can use the result too, and is not in the number of uses anymore
        return is_condition && context.uses.is_in_one_block(comparison.result) && context.uses.get_count(comparison.result) == 1 ? &comparison : nullptr;
    }

    void block_end_lowering::lower(lowering_context &context, const instruction &instruction) {
        switch (instruction.operation) {
            case opcode::jump:
                continue_with(context, get_targets(context.function, instruction)[0]);
                break;
            case opcode::branch:
                lower_branch(context, instruction);
                break;
            case opcode::return_values:
                context.code.functions.return_values(get_registers(context, context.function.get_operands(instruction)));
                break;
            case opcode::exit: {
                const auto exit_code = context.code.values.create_register(machine_type::i64);
                context.code.conversions.extend_unsigned(exit_code, context.get_operand(instruction, 0));
                context.code.functions.leave(context.create_constant(machine_type::i64, leave_reason::exit), exit_code);
                break;
            }
            default:
                throw backend_exception("The instruction belongs to another domain.");
        }
    }
} // shade
