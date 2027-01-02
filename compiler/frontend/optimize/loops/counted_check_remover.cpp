//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "counted_check_remover.hpp"

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <utility>
#include <vector>

#include <shared/bytecode/bytecode_block.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/instruction.hpp>
#include <shared/bytecode/opcode.hpp>

#include "../instruction_removals.hpp"
#include "../register_definitions.hpp"
#include "index_ranges.hpp"

namespace shade {
    namespace {
        class known_indexes {
            private:
                const register_definitions p_definitions;
                const index_ranges p_ranges;

            public:
                known_indexes(const bytecode_function &function, const loop_structure &loops, const counted_loops &counted) : p_definitions(function), p_ranges(function, loops, counted, p_definitions) {
                }

                [[nodiscard]] bool always_fits(const register_number index, const register_number length, const block_number block) const {
                    if (const auto *const loop = p_ranges.find_loop(index, block); loop != nullptr && loop->limit == length && loop->start_value && *loop->start_value >= 0) {
                        return true;
                    }

                    const auto constant_length = p_ranges.find_constant(length);

                    if (!constant_length) {
                        return false;
                    }

                    const auto range = p_ranges.find_range(index, block);

                    return range && range->smallest >= 0 && static_cast<uint64_t>(range->largest) < *constant_length;
                }
        };
    }

    void counted_check_remover::run(bytecode_function &function, const loop_structure &loops, const counted_loops &counted) {
        const known_indexes indexes(function, loops, counted);
        instruction_removals removals(function);

        for (size_t block_index = 0; block_index < function.blocks.size(); ++block_index) {
            const auto block = create_number<block_number>(block_index);

            //the counter has no range after the loop
            if (!loops.find_innermost_loop(block)) {
                continue;
            }

            const auto &instructions = function.blocks[block_index].instructions;

            for (size_t index = 0; index < instructions.size(); ++index) {
                if (instructions[index].operation != opcode::check_bounds) {
                    continue;
                }

                const auto operands = function.get_operands(instructions[index]);

                if (indexes.always_fits(operands[0], operands[1], block)) {
                    removals.add(block, index);
                }
            }
        }

        removals.apply(function);
    }
} // shade
