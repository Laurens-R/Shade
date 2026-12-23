//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "block_end_lowering.hpp"

#include <span>
#include <vector>

#include <shared/bytecode/block_targets.hpp>
#include <shared/bytecode/opcode.hpp>

#include "../backend_exception.hpp"
#include "../leave_reason.hpp"
#include "argument_copier.hpp"

namespace shade {
    namespace {
        std::vector<machine_register> get_registers(const lowering_context &context, const std::span<const register_number> numbers) {
            std::vector<machine_register> registers;

            for (const auto number : numbers) {
                registers.push_back(context.get_register(number));
            }

            return registers;
        }

        void jump_to(const lowering_context &context, const block_target &target) {
            const auto &parameters = context.function.blocks[get_index(target.block)].parameters;

            argument_copier::copy(context.code, get_registers(context, parameters), get_registers(context, context.function.get_arguments(target)));
            context.code.control.jump(context.blocks[get_index(target.block)]);
        }

        void lower_branch(const lowering_context &context, const instruction &instruction) {
            const auto targets = get_targets(context.function, instruction);
            const auto &control = context.code.control;
            const auto condition = context.get_operand(instruction, 0);

            if (targets[0].argument_count == 0) {
                control.jump_if_true(condition, context.blocks[get_index(targets[0].block)]);
                jump_to(context, targets[1]);
                return;
            }

            //the arguments can only be copied after the choice, because the other block does not expect them
            const auto if_true = control.create_label();
            control.jump_if_true(condition, if_true);
            jump_to(context, targets[1]);
            control.place_label(if_true);
            jump_to(context, targets[0]);
        }
    }

    void block_end_lowering::lower(lowering_context &context, const instruction &instruction) {
        switch (instruction.operation) {
            case opcode::jump:
                jump_to(context, get_targets(context.function, instruction)[0]);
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
