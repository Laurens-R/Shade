//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_TYPED_INSTRUCTION_HPP
#define SHADE_TYPED_INSTRUCTION_HPP

#include <cstddef>

#include "bytecode_function.hpp"
#include "bytecode_number.hpp"
#include "bytecode_program.hpp"
#include "bytecode_type.hpp"
#include "instruction.hpp"

namespace shade {
    /// An instruction with the function and the program that it belongs to, so that a domain can check its types.
    struct typed_instruction {
        const bytecode_program &program;
        const bytecode_function &function;
        const instruction &current;

        [[nodiscard]] bytecode_type get_operand_type(const size_t index) const {
            return function.register_types[get_index(function.get_operands(current)[index])];
        }

        [[nodiscard]] bytecode_type get_result_type(const size_t index = 0) const {
            return function.register_types[get_index(current.result) + index];
        }
    };
} // shade

#endif //SHADE_TYPED_INSTRUCTION_HPP
