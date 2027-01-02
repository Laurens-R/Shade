//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "read_places.hpp"

#include <algorithm>

#include <shared/bytecode/block_targets.hpp>
#include <shared/bytecode/instruction.hpp>

#include "../instruction_removals.hpp"

namespace shade {
    namespace {
        bool writes_to_first_operand(const opcode operation) {
            return operation == opcode::store || operation == opcode::clear_memory || operation == opcode::copy_memory;
        }

        /// Whether the address itself is only used to write to, or to make another address that counts as a use of its own.
        bool is_written(const opcode operation, const size_t operand_index) {
            return operand_index == 0 && (writes_to_first_operand(operation) || operation == opcode::offset_address || operation == opcode::element_address);
        }
    }

    read_places::read_places(const opcode address_operation, const size_t count) : p_address_operation(address_operation), p_is_read(count, false) {
    }

    std::optional<size_t> read_places::find_place(const register_definitions &definitions, const register_number address) const {
        const auto *const definition = definitions.get(definitions.get_base_address(address));

        return definition != nullptr && definition->operation == p_address_operation ? std::optional<size_t>(definition->reference) : std::nullopt;
    }

    void read_places::add_reads(const bytecode_function &function, const register_definitions &definitions) {
        const auto add_read = [&](const register_number value) {
            if (const auto place = find_place(definitions, value)) {
                p_is_read[*place] = true;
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
    }

    bool read_places::has_unread_place() const {
        return std::ranges::contains(p_is_read, false);
    }

    bool read_places::remove_writes(bytecode_function &function, const register_definitions &definitions) const {
        const auto is_unused = [&](const instruction &instruction) {
            const auto place = writes_to_first_operand(instruction.operation) ? find_place(definitions, function.get_operands(instruction)[0]) : std::nullopt;

            return place && !p_is_read[*place];
        };

        instruction_removals removals(function);
        bool has_removals = false;

        for (size_t block = 0; block < function.blocks.size(); ++block) {
            const auto &instructions = function.blocks[block].instructions;

            for (size_t index = 0; index < instructions.size(); ++index) {
                if (is_unused(instructions[index])) {
                    removals.add(create_number<block_number>(block), index);
                    has_removals = true;
                }
            }
        }

        removals.apply(function);

        return has_removals;
    }
} // shade
