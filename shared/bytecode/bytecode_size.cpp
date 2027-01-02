//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "bytecode_size.hpp"

#include <algorithm>

#include "../limits.hpp"
#include "block_targets.hpp"
#include "bytecode_type.hpp"
#include "opcode.hpp"
#include "simd_usage.hpp"

namespace shade {
    size_t bytecode_size::get_size(const bytecode_function &function) {
        size_t size = 0;

        for (const auto &block : function.blocks) {
            size += get_size(function, block);
        }

        return size;
    }

    size_t bytecode_size::get_size(const bytecode_function &function, const bytecode_block &block) {
        size_t size = 0;

        for (const auto &instruction : block.instructions) {
            size += 1 + size_t{instruction.operand_count};

            if (instruction.operation == opcode::simd_shuffle && shade::get_size(instruction.type) == 32) {
                size += limits::additional_shuffle_size;
            }

            for (const auto &target : get_targets(function, instruction)) {
                size += target.argument_count;
            }
        }

        return size;
    }

    size_t bytecode_size::get_size_in_program(const bytecode_function &function) {
        return get_size(function) + limits::function_size_in_program;
    }

    size_t bytecode_size::get_size(const bytecode_program &program) {
        size_t size = 0;

        for (const auto &function : program.functions) {
            size += get_size_in_program(function);
        }

        return size;
    }

    size_t bytecode_size::get_stack_size(const bytecode_function &function) {
        size_t size = 0;

        for (const auto &slot : function.slots) {
            //stops above the maximum, because the sum of very large slots does not have to fit
            size += std::min<size_t>(slot.size, limits::maximum_slots_size) + slot.alignment;

            if (size > limits::maximum_slots_size) {
                return size;
            }
        }

        return size + simd_usage::get_stack_size(function);
    }
} // shade
