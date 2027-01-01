//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "simd_usage.hpp"

#include <algorithm>
#include <cstdint>
#include <optional>
#include <vector>

#include "block_targets.hpp"
#include "bytecode_number.hpp"
#include "bytecode_type.hpp"

namespace shade {
    namespace {
        /// Where a register contains a value that is needed.
        struct register_range {
            std::optional<block_number> block{};
            /// The last instruction of the block that uses it, or the one that makes it.
            size_t last_instruction = 0;
            bool is_in_one_block = true;
        };

        /// The sizes of the values that exist at the same time. Registers of 16 and 32 bytes are never exchanged, so each size has a maximum of its own.
        class size_counter {
            private:
                size_t p_size = 0;
                size_t p_largest_size = 0;

            public:
                void add(const size_t size) {
                    p_size += size;
                    p_largest_size = std::max(p_largest_size, p_size);
                }

                void remove(const size_t size) {
                    p_size -= size;
                }

                [[nodiscard]] size_t get_largest_size() const {
                    return p_largest_size;
                }
        };

        class register_ranges {
            private:
                const bytecode_function &p_function;
                /// With the number of the register as the index. Only filled in for a SIMD value.
                std::vector<register_range> p_ranges;

                void add_use(const register_number value, const block_number block, const size_t instruction_index) {
                    if (!contains_simd(value)) {
                        return;
                    }

                    auto &range = p_ranges[get_index(value)];
                    range.is_in_one_block = range.is_in_one_block && range.block.value_or(block) == block;
                    range.block = block;
                    range.last_instruction = instruction_index;
                }

            public:
                explicit register_ranges(const bytecode_function &function) : p_function(function), p_ranges(function.register_types.size()) {
                    for (size_t index = 0; index < function.blocks.size(); ++index) {
                        const auto &[parameters, instructions] = function.blocks[index];

                        for (const auto parameter : parameters) {
                            //every jump to the block gives it a value
                            p_ranges[get_index(parameter)].is_in_one_block = false;
                        }

                        for (size_t instruction_index = 0; instruction_index < instructions.size(); ++instruction_index) {
                            for_each_register(instructions[instruction_index], [&](const register_number value) {
                                add_use(value, create_number<block_number>(index), instruction_index);
                            });
                        }
                    }
                }

                [[nodiscard]] bool contains_simd(const register_number value) const {
                    return is_simd(p_function.register_types[get_index(value)]);
                }

                [[nodiscard]] const register_range &get(const register_number value) const {
                    return p_ranges[get_index(value)];
                }

                /// The results, the operands and the arguments of the targets.
                void for_each_register(const instruction &instruction, const auto &use_register) const {
                    for (size_t index = 0; index < instruction.result_count; ++index) {
                        use_register(create_number<register_number>(get_index(instruction.result) + index));
                    }

                    for (const auto operand : p_function.get_operands(instruction)) {
                        use_register(operand);
                    }

                    for (const auto &target : get_targets(p_function, instruction)) {
                        for (const auto argument : p_function.get_arguments(target)) {
                            use_register(argument);
                        }
                    }
                }
        };
    }

    bool simd_usage::uses_simd(const bytecode_function &function) {
        return std::ranges::any_of(function.register_types, [](const bytecode_type type) { return is_simd(type); });
    }

    bool simd_usage::uses_simd(const bytecode_program &program) {
        //every value is in a register, so nothing else has to be checked
        return std::ranges::any_of(program.functions, [](const bytecode_function &function) { return uses_simd(function); });
    }

    size_t simd_usage::get_stack_size(const bytecode_function &function) {
        if (!uses_simd(function)) {
            return 0;
        }

        const register_ranges ranges(function);
        size_t size = 0;

        for (size_t index = 0; index < function.register_types.size(); ++index) {
            const auto value = create_number<register_number>(index);

            if (ranges.contains_simd(value) && !ranges.get(value).is_in_one_block) {
                size += get_size(function.register_types[index]);
            }
        }

        size_counter small_values;
        size_counter large_values;
        //a register can be more than one operand of an instruction, but ends once
        std::vector<register_number> ended_values;

        for (const auto &block : function.blocks) {
            for (size_t index = 0; index < block.instructions.size(); ++index) {
                const auto &instruction = block.instructions[index];
                const auto get_counter = [&](const register_number value) -> size_counter & {
                    return get_size(function.register_types[get_index(value)]) == get_size(bytecode_type::i8x16) ? small_values : large_values;
                };

                for (size_t result = 0; result < instruction.result_count; ++result) {
                    const auto value = create_number<register_number>(get_index(instruction.result) + result);

                    if (ranges.contains_simd(value) && ranges.get(value).is_in_one_block) {
                        get_counter(value).add(get_size(function.register_types[get_index(value)]));
                    }
                }

                ended_values.clear();
                ranges.for_each_register(instruction, [&](const register_number value) {
                    const auto &range = ranges.get(value);

                    if (ranges.contains_simd(value) && range.is_in_one_block && range.last_instruction == index && !std::ranges::contains(ended_values, value)) {
                        ended_values.push_back(value);
                        get_counter(value).remove(get_size(function.register_types[get_index(value)]));
                    }
                });
            }
        }

        return size + small_values.get_largest_size() + large_values.get_largest_size();
    }
} // shade
