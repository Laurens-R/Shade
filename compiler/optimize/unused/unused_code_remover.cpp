//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "unused_code_remover.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <span>
#include <vector>

#include <shared/bytecode/block_targets.hpp>
#include <shared/bytecode/bytecode_block.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/instruction.hpp>
#include <shared/utils/grouped_values.hpp>

#include "../instruction_effects.hpp"

namespace shade {
    namespace {
        /// Finds the registers that are needed for something that a program can notice.
        class needed_registers {
            private:
                /// What gives a register its value: an instruction, or a parameter of a block.
                struct value_source {
                    const instruction *definition = nullptr;
                    uint32_t block = 0;
                    uint32_t parameter_index = 0;
                };

                const bytecode_function &p_function;
                std::vector<value_source> p_sources;
                /// For each block with parameters the indexes of the targets that continue with it.
                grouped_values p_targets;
                std::vector<bool> p_is_needed;
                std::vector<register_number> p_new_registers;

                void add(const register_number value) {
                    if (!contains(value)) {
                        p_is_needed[get_index(value)] = true;
                        p_new_registers.push_back(value);
                    }
                }

                void add_all(const std::span<const register_number> values) {
                    for (const auto value : values) {
                        add(value);
                    }
                }

                void add_block(const size_t index) {
                    const auto &block = p_function.blocks[index];

                    for (size_t parameter_index = 0; parameter_index < block.parameters.size(); ++parameter_index) {
                        p_sources[get_index(block.parameters[parameter_index])] = {.block = static_cast<uint32_t>(index), .parameter_index = static_cast<uint32_t>(parameter_index)};
                    }

                    for (const auto &instruction : block.instructions) {
                        for (size_t result_index = 0; result_index < instruction.result_count; ++result_index) {
                            p_sources[get_index(instruction.result) + result_index] = {.definition = &instruction};
                        }

                        if (!only_gives_result(instruction)) {
                            add_all(p_function.get_operands(instruction));
                        }

                        const auto targets = get_targets(p_function, instruction);

                        for (size_t target_index = 0; target_index < targets.size(); ++target_index) {
                            if (targets[target_index].argument_count > 0) {
                                p_targets.add(get_index(targets[target_index].block), instruction.reference + target_index);
                            }
                        }
                    }
                }

            public:
                explicit needed_registers(const bytecode_function &function) : p_function(function), p_sources(function.register_types.size()), p_targets(function.blocks.size()), p_is_needed(function.register_types.size(), false) {
                    for (size_t index = 0; index < function.blocks.size(); ++index) {
                        add_block(index);
                    }

                    p_targets.finish();

                    //the parameters of the function itself are part of its signature
                    add_all(function.blocks[0].parameters);

                    while (!p_new_registers.empty()) {
                        const auto &source = p_sources[get_index(p_new_registers.back())];
                        p_new_registers.pop_back();

                        if (source.definition != nullptr) {
                            add_all(function.get_operands(*source.definition));
                            continue;
                        }

                        for (const auto target : p_targets.get(source.block)) {
                            add(function.get_arguments(function.targets[target])[source.parameter_index]);
                        }
                    }
                }

                [[nodiscard]] bool contains(const register_number value) const {
                    return p_is_needed[get_index(value)];
                }
        };

        /// The arguments must go before the parameters, because these tell which arguments are not needed.
        void remove_arguments(bytecode_function &function, const needed_registers &needed) {
            for (auto &target : function.targets) {
                const auto &parameters = function.blocks[get_index(target.block)].parameters;

                //a target that is not used anymore does not have to fit its block
                if (target.argument_count == 0 || target.argument_count != parameters.size()) {
                    continue;
                }

                const auto arguments = std::span(function.operands).subspan(target.first_argument, target.argument_count);
                uint32_t count = 0;

                for (size_t index = 0; index < arguments.size(); ++index) {
                    if (needed.contains(parameters[index])) {
                        arguments[count++] = arguments[index];
                    }
                }

                target.argument_count = count;
            }
        }
    }

    void unused_code_remover::run(bytecode_function &function) {
        const needed_registers needed(function);
        remove_arguments(function, needed);

        for (auto &[parameters, instructions] : function.blocks) {
            std::erase_if(parameters, [&needed](const register_number parameter) {
                return !needed.contains(parameter);
            });

            std::erase_if(instructions, [&needed](const instruction &instruction) {
                //an instruction that only gives a result has exactly one
                return only_gives_result(instruction) && !needed.contains(instruction.result);
            });
        }
    }
} // shade
