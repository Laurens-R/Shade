//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "value_simplifier.hpp"

#include <shared/bytecode/block_dominance.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/opcode.hpp>

#include "address_simplifier.hpp"
#include "constant_calculator.hpp"
#include "known_call_simplifier.hpp"
#include "neutral_operand_remover.hpp"
#include "power_of_two_simplifier.hpp"
#include "select_simplifier.hpp"
#include "simd_simplifier.hpp"
#include "value_context.hpp"

namespace shade {
    namespace {
        void simplify(value_context &context, instruction &instruction) {
            switch (instruction.operation) {
                case opcode::offset_address:
                case opcode::element_address:
                    address_simplifier::simplify(context, instruction);
                    return;
                case opcode::call_address:
                    known_call_simplifier::simplify(context, instruction);
                    return;
                case opcode::select:
                    select_simplifier::simplify(context, instruction);
                    return;
                case opcode::simd_splat:
                case opcode::simd_reinterpret:
                    simd_simplifier::simplify(context, instruction);
                    return;
                default:
                    break;
            }

            //the calculations, comparisons and conversions
            if (instruction.operation < opcode::add || instruction.operation > opcode::integer_to_address) {
                return;
            }

            //the first one gives the best result
            if (!constant_calculator::simplify(context, instruction) && !neutral_operand_remover::simplify(context, instruction)) {
                power_of_two_simplifier::simplify(context, instruction);
            }
        }
    }

    void value_simplifier::run(bytecode_program &program, bytecode_function &function, const size_t room) {
        value_context context(program, function, room);

        //in this order, every operand has been simplified before the instruction that uses it
        for (const auto block : block_dominance::find_ordered_blocks(function)) {
            for (auto &instruction : function.blocks[get_index(block)].instructions) {
                context.update_operands(instruction);
                simplify(context, instruction);
            }
        }

        context.finish();
    }
} // shade
