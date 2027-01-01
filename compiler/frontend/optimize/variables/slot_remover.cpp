//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "slot_remover.hpp"

#include <cstdint>
#include <ranges>
#include <vector>

#include <shared/bytecode/block_dominance.hpp>
#include <shared/bytecode/block_targets.hpp>
#include <shared/bytecode/bytecode_block.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/opcode.hpp>

#include "../added_constants.hpp"
#include "../instruction_removals.hpp"
#include "../register_definitions.hpp"
#include "../register_replacements.hpp"
#include "joined_parts.hpp"
#include "slot_uses.hpp"

namespace shade {
    namespace {
        /// Goes through the blocks with the current value of each part.
        class part_values {
            private:
                struct replaced_value {
                    size_t part = 0;
                    register_number value = no_register;
                };

                struct open_block {
                    block_number block{};
                    /// The number of replaced values before this block.
                    size_t replaced_count = 0;
                };

                bytecode_function &p_function;
                const slot_uses &p_uses;
                const joined_parts &p_joined;
                instruction_removals p_removals;
                register_replacements p_replacements;
                /// Without a register if nothing has been written yet.
                std::vector<register_number> p_values;
                std::vector<replaced_value> p_replaced_values;
                added_constants p_constants;

                register_number add_register(const bytecode_type type) {
                    p_function.register_types.push_back(type);

                    return create_number<register_number>(p_function.register_types.size() - 1);
                }

                register_number get_value(const size_t part) {
                    return p_values[part] == no_register ? p_constants.get(p_uses.get_parts()[part].type, 0) : p_values[part];
                }

                void set_value(const size_t part, const register_number value) {
                    p_replaced_values.push_back({.part = part, .value = p_values[part]});
                    p_values[part] = value;
                }

                /// Gives the parts the values again that they had before the last blocks.
                void restore_values(const size_t replaced_count) {
                    while (p_replaced_values.size() > replaced_count) {
                        const auto [part, value] = p_replaced_values.back();
                        p_values[part] = value;
                        p_replaced_values.pop_back();
                    }
                }

                void add_parameters(const block_number block) {
                    for (const auto part : p_joined.get_parameters(block)) {
                        const auto parameter = add_register(p_uses.get_parts()[part].type);
                        p_function.blocks[get_index(block)].parameters.push_back(parameter);
                        set_value(part, parameter);
                    }
                }

                /// Makes an instruction of a `load` or `store` that uses one element of a SIMD value, with the complete value as its first operand.
                void use_element(instruction &instruction, const size_t part, const uint32_t element) {
                    std::vector operands = {get_value(part)};
                    const bool is_load = instruction.operation == opcode::load;

                    if (!is_load) {
                        operands.push_back(p_function.get_operands(instruction)[1]);
                        instruction.result = add_register(p_uses.get_parts()[part].type);
                        instruction.result_count = 1;
                        set_value(part, instruction.result);
                    }

                    instruction.operation = is_load ? opcode::simd_extract : opcode::simd_insert;
                    instruction.type = p_uses.get_parts()[part].type;
                    instruction.fixed_value = element;
                    instruction.first_operand = static_cast<uint32_t>(p_function.operands.size());
                    instruction.operand_count = static_cast<uint16_t>(operands.size());
                    p_function.operands.append_range(operands);
                }

                void remove_instruction(const instruction &instruction, const size_t first, const size_t count) {
                    if (instruction.operation == opcode::load) {
                        p_replacements.add(instruction.result, get_value(first));
                    } else if (instruction.operation == opcode::store) {
                        set_value(first, p_replacements.get(p_function.get_operands(instruction)[1]));
                    } else {
                        for (size_t part = first; part < first + count; ++part) {
                            set_value(part, p_constants.get(p_uses.get_parts()[part].type, 0));
                        }
                    }
                }

                void replace_instructions(const block_number block) {
                    auto &instructions = p_function.blocks[get_index(block)].instructions;

                    for (size_t index = 0; index < instructions.size(); ++index) {
                        if (!p_uses.is_removed(instructions[index])) {
                            continue;
                        }

                        const auto [first, count, element] = p_uses.get_used_parts(instructions[index]);

                        if (element) {
                            use_element(instructions[index], first, *element);
                        } else {
                            remove_instruction(instructions[index], first, count);
                            p_removals.add(block, index);
                        }
                    }
                }

                void add_arguments(const block_number block) {
                    const auto &last_instruction = p_function.blocks[get_index(block)].instructions.back();
                    const size_t target_count = get_targets(p_function, last_instruction).size();

                    for (size_t index = 0; index < target_count; ++index) {
                        auto &target = p_function.targets[last_instruction.reference + index];
                        const auto parts = p_joined.get_parameters(target.block);

                        if (parts.empty()) {
                            continue;
                        }

                        //all arguments must be behind each other, so the ones that it already had are copied
                        auto &operands = p_function.operands;
                        const size_t first_argument = operands.size();

                        for (size_t argument = 0; argument < target.argument_count; ++argument) {
                            operands.push_back(operands[target.first_argument + argument]);
                        }

                        for (const auto part : parts) {
                            operands.push_back(get_value(part));
                        }

                        target.first_argument = static_cast<uint32_t>(first_argument);
                        target.argument_count = static_cast<uint32_t>(operands.size() - first_argument);
                    }
                }

            public:
                part_values(bytecode_program &program, bytecode_function &function, const slot_uses &uses, const joined_parts &joined) : p_function(function), p_uses(uses), p_joined(joined), p_removals(function), p_replacements(function.register_types.size()), p_values(uses.get_parts().size(), no_register), p_constants(program, function) {
                }

                void replace_reachable_blocks(const block_dominance &dominance) {
                    std::vector<open_block> path;

                    for (const auto block : dominance.get_tree_ordered_blocks()) {
                        while (!path.empty() && !dominance.dominates(path.back().block, block)) {
                            restore_values(path.back().replaced_count);
                            path.pop_back();
                        }

                        path.push_back({.block = block, .replaced_count = p_replaced_values.size()});
                        add_parameters(block);
                        replace_instructions(block);
                        add_arguments(block);
                    }

                    restore_values(0);
                }

                /// This code never runs, but must stay correct. No value is followed through it, because the instructions can use each other in a circle.
                void replace_unreachable_block(const block_number block) {
                    const auto &instructions = p_function.blocks[get_index(block)].instructions;

                    for (size_t index = 0; index < instructions.size(); ++index) {
                        if (!p_uses.is_removed(instructions[index])) {
                            continue;
                        }

                        if (instructions[index].operation == opcode::load) {
                            p_replacements.add(instructions[index].result, p_constants.get(instructions[index].type, 0));
                        }

                        p_removals.add(block, index);
                    }

                    add_arguments(block);
                }

                void finish() {
                    p_replacements.apply(p_function);
                    p_removals.apply(p_function);
                    p_constants.insert();
                }
        };
    }

    void slot_remover::run(bytecode_program &program, bytecode_function &function, const size_t room) {
        if (function.slots.empty()) {
            return;
        }

        const register_definitions definitions(function);
        const slot_uses uses(function, definitions);

        if (uses.get_parts().empty()) {
            return;
        }

        const block_dominance dominance(function);
        const joined_parts joined(function, dominance, uses);

        //a constant for each type is the most that is added next to the arguments
        if (joined.get_argument_count() + bytecode_type_count > room) {
            return;
        }

        part_values values(program, function, uses, joined);
        values.replace_reachable_blocks(dominance);

        for (size_t index = 0; index < function.blocks.size(); ++index) {
            if (const auto block = create_number<block_number>(index); !dominance.is_reachable(block)) {
                values.replace_unreachable_block(block);
            }
        }

        values.finish();
    }
} // shade
