//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "unused_slot_remover.hpp"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <vector>

#include <shared/bytecode/block_targets.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/opcode.hpp>

#include "../instruction_removals.hpp"
#include "../register_definitions.hpp"

namespace shade {
    namespace {
        /// The slot that the address is in, if that is known.
        std::optional<size_t> find_slot(const register_definitions &definitions, const register_number address) {
            const auto *const definition = definitions.get(definitions.get_base_address(address));

            return definition != nullptr && definition->operation == opcode::slot_address ? std::optional<size_t>(definition->reference) : std::nullopt;
        }

        bool writes_to_first_operand(const opcode operation) {
            return operation == opcode::store || operation == opcode::clear_memory || operation == opcode::copy_memory;
        }

        /// Whether the address itself is only used to write to, or to make another address that counts as a use of its own.
        bool is_written(const opcode operation, const size_t operand_index) {
            return operand_index == 0 && (writes_to_first_operand(operation) || operation == opcode::offset_address || operation == opcode::element_address);
        }

        std::vector<bool> find_read_slots(const bytecode_function &function, const register_definitions &definitions) {
            std::vector<bool> is_read(function.slots.size(), false);

            const auto add_read = [&](const register_number value) {
                if (const auto slot = find_slot(definitions, value)) {
                    is_read[*slot] = true;
                }
            };

            for (const auto &block : function.blocks) {
                for (const auto &instruction : block.instructions) {
                    const auto operands = function.get_operands(instruction);

                    for (size_t index = 0; index < operands.size(); ++index) {
                        if (!is_written(instruction.operation, index)) {
                            add_read(operands[index]);
                        }
                    }

                    for (const auto &target : get_targets(function, instruction)) {
                        std::ranges::for_each(function.get_arguments(target), add_read);
                    }
                }
            }

            return is_read;
        }
    }

    void unused_slot_remover::run(bytecode_function &function) {
        if (function.slots.empty()) {
            return;
        }

        const register_definitions definitions(function);
        const auto is_read = find_read_slots(function, definitions);

        if (std::ranges::all_of(is_read, [](const bool is_slot_read) { return is_slot_read; })) {
            return;
        }

        const auto is_unused = [&](const instruction &instruction) {
            const auto slot = writes_to_first_operand(instruction.operation) ? find_slot(definitions, function.get_operands(instruction)[0]) : std::nullopt;

            return slot && !is_read[*slot];
        };

        instruction_removals removals(function);

        for (size_t block = 0; block < function.blocks.size(); ++block) {
            const auto &instructions = function.blocks[block].instructions;

            for (size_t index = 0; index < instructions.size(); ++index) {
                if (is_unused(instructions[index])) {
                    removals.add(create_number<block_number>(block), index);
                }
            }
        }

        removals.apply(function);
    }
} // shade
