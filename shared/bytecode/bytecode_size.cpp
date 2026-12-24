//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "bytecode_size.hpp"

#include "../limits.hpp"
#include "block_targets.hpp"

namespace shade {
    size_t bytecode_size::get_size(const bytecode_function &function) {
        size_t size = 0;

        for (const auto &block : function.blocks) {
            for (const auto &instruction : block.instructions) {
                size += 1 + size_t{instruction.operand_count};

                for (const auto &target : get_targets(function, instruction)) {
                    size += target.argument_count;
                }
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
} // shade
