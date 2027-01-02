//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "repetition_remover.hpp"

#include <cstddef>
#include <optional>
#include <span>

#include <shared/bytecode/block_dominance.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/instruction.hpp>

#include "../instruction_removals.hpp"
#include "../register_definitions.hpp"
#include "../register_replacements.hpp"
#include "calculation_reuser.hpp"
#include "compared_check_remover.hpp"
#include "equal_instructions.hpp"
#include "known_check_remover.hpp"
#include "load_reuser.hpp"
#include "repeated_check_remover.hpp"

namespace shade {
    namespace {
        size_t count_instructions(const bytecode_function &function) {
            size_t count = 0;

            for (const auto &block : function.blocks) {
                count += block.instructions.size();
            }

            return count;
        }
    }

    void repetition_remover::run(bytecode_function &function) {
        const block_dominance dominance(function);
        const register_definitions definitions(function);
        equal_instructions equal(function, dominance, count_instructions(function));
        calculation_reuser calculations(function, equal);
        repeated_check_remover checks(equal);
        compared_check_remover compared_checks(function, definitions, dominance);
        load_reuser loads(function, definitions);
        instruction_removals removals(function);
        register_replacements replacements(function.register_types.size());

        //in this order, everything that has always run before a block has been visited before it
        for (const auto number : dominance.get_tree_ordered_blocks()) {
            const auto &block = function.blocks[get_index(number)];
            loads.forget_all();
            compared_checks.start_block(number);

            for (size_t index = 0; index < block.instructions.size(); ++index) {
                const auto &instruction = block.instructions[index];

                for (auto &operand : std::span(function.operands).subspan(instruction.first_operand, instruction.operand_count)) {
                    operand = replacements.get(operand);
                }

                if (known_check_remover::can_remove(function, definitions, instruction) || compared_checks.can_remove(instruction) || checks.can_remove(instruction, number)) {
                    removals.add(number, index);
                    continue;
                }

                auto value = calculations.find_result(number, instruction);

                if (!value) {
                    value = loads.find_value(instruction);
                }

                if (value) {
                    replacements.add(instruction.result, *value);
                    removals.add(number, index);
                }
            }

            compared_checks.end_block(number);
        }

        replacements.apply(function);
        removals.apply(function);
    }
} // shade
