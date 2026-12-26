//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "text_count_remover.hpp"

#include <algorithm>
#include <cstddef>
#include <iterator>
#include <ranges>
#include <vector>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/instruction_effect.hpp>
#include <shared/bytecode/opcode.hpp>
#include <shared/bytecode/runtime_function.hpp>

#include "../instruction_effects.hpp"
#include "../instruction_removals.hpp"

namespace shade {
    namespace {
        struct shared_text {
            register_number text = no_register;
            /// The place of the call in its block.
            size_t index = 0;
        };

        bool is_call_of(const instruction &instruction, const function_number function) {
            return instruction.operation == opcode::call && create_number<function_number>(instruction.reference) == function;
        }

        /// Whether a text can be released by the instruction. The text would then need the count that it gets from the pair.
        bool can_release(const instruction &instruction) {
            if (get_effect(instruction) != instruction_effect::calls) {
                return false;
            }

            if (instruction.operation != opcode::call_runtime) {
                return true;
            }

            const auto function = static_cast<runtime_function>(instruction.reference);

            return function == runtime_function::free_block || function == runtime_function::add_released || function == runtime_function::take_step;
        }
    }

    void text_count_remover::run(const bytecode_program &program, bytecode_function &function) {
        if (!program.share_text_function || !program.release_text_function) {
            return;
        }

        instruction_removals removals(function);
        //the calls of "share a text" of which the "release a text" can still come
        std::vector<shared_text> shared_texts;

        for (size_t number = 0; number < function.blocks.size(); ++number) {
            const auto block = create_number<block_number>(number);
            const auto &instructions = function.blocks[number].instructions;
            shared_texts.clear();

            for (size_t index = 0; index < instructions.size(); ++index) {
                const auto &instruction = instructions[index];

                if (is_call_of(instruction, *program.share_text_function)) {
                    shared_texts.push_back({.text = function.get_operands(instruction)[0], .index = index});
                    continue;
                }

                if (is_call_of(instruction, *program.release_text_function)) {
                    const auto pair = std::ranges::find(shared_texts | std::views::reverse, function.get_operands(instruction)[0], &shared_text::text);

                    if (pair != shared_texts.rend()) {
                        removals.add(block, pair->index);
                        removals.add(block, index);
                        shared_texts.erase(std::prev(pair.base()));
                        continue;
                    }
                }

                if (can_release(instruction)) {
                    shared_texts.clear();
                }
            }
        }

        removals.apply(function);
    }
} // shade
