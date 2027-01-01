//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "unused_data_remover.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <ranges>
#include <utility>
#include <vector>

#include <shared/bytecode/external_function.hpp>
#include <shared/bytecode/opcode_properties.hpp>
#include <shared/bytecode/opcode_table.hpp>

namespace shade {
    namespace {
        /// Removes the values of the list that no instruction with this kind of reference refers to, unless `must_stay` is true for the value.
        template <typename type, typename condition_type>
        void remove_unused(bytecode_program &program, std::vector<type> &values, const reference_kind kind, const condition_type &must_stay) {
            const auto for_each_reference = [&program, kind](const auto &action) {
                for (auto &function : program.functions) {
                    for (auto &block : function.blocks) {
                        for (auto &instruction : block.instructions) {
                            if (get_properties(instruction.operation).reference == kind) {
                                action(instruction.reference);
                            }
                        }
                    }
                }
            };

            auto is_used = std::ranges::to<std::vector<bool>>(values | std::views::transform(must_stay));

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

        template <typename type>
        void remove_unused(bytecode_program &program, std::vector<type> &values, const reference_kind kind) {
            remove_unused(program, values, kind, [](const type &) { return false; });
        }
    }

    void unused_data_remover::run(bytecode_program &program) {
        remove_unused(program, program.constant_data, reference_kind::data);
        remove_unused(program, program.module_variables, reference_kind::variable);
        remove_unused(program, program.signatures, reference_kind::signature);
        remove_unused(program, program.simd_rows.rows, reference_kind::simd_data);
        //`load` reports a function that the host does not have, also if it is never called
        remove_unused(program, program.external_functions, reference_kind::external_function, [](const external_function &function) { return function.kind == external_function_kind::host; });
    }
} // shade
