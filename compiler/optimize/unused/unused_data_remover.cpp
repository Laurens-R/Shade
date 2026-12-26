//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "unused_data_remover.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

#include <shared/bytecode/opcode.hpp>

namespace shade {
    namespace {
        /// Removes the values of the list that the instructions with this operation do not refer to.
        template <typename type>
        void remove_unused(bytecode_program &program, std::vector<type> &values, const opcode operation) {
            const auto for_each_reference = [&program, operation](const auto &action) {
                for (auto &function : program.functions) {
                    for (auto &block : function.blocks) {
                        for (auto &instruction : block.instructions) {
                            if (instruction.operation == operation) {
                                action(instruction.reference);
                            }
                        }
                    }
                }
            };

            std::vector<bool> is_used(values.size(), false);

            for_each_reference([&is_used](const uint32_t reference) {
                is_used[reference] = true;
            });

            if (!std::ranges::contains(is_used, false)) {
                return;
            }

            std::vector<uint32_t> new_numbers(values.size());
            std::vector<type> used_values;

            for (size_t index = 0; index < values.size(); ++index) {
                if (is_used[index]) {
                    new_numbers[index] = static_cast<uint32_t>(used_values.size());
                    used_values.push_back(std::move(values[index]));
                }
            }

            values = std::move(used_values);

            for_each_reference([&new_numbers](uint32_t &reference) {
                reference = new_numbers[reference];
            });
        }
    }

    void unused_data_remover::run(bytecode_program &program) {
        remove_unused(program, program.constant_data, opcode::data_address);
        remove_unused(program, program.signatures, opcode::call_address);
    }
} // shade
