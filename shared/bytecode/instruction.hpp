//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_INSTRUCTION_HPP
#define SHADE_INSTRUCTION_HPP

#include <cstdint>

#include "bytecode_number.hpp"
#include "bytecode_type.hpp"
#include "opcode.hpp"

namespace shade {
    /// One instruction. Its operands are in `operands` of the function.
    struct instruction {
        /// A value that is known during compilation: the bits of a constant, an offset or a size.
        uint64_t fixed_value = 0;
        /// The first result. A second one has the next number.
        register_number result = no_register;
        /// The place of the first operand in `operands` of the function.
        uint32_t first_operand = 0;
        /// The number of what the instruction refers to, see `reference_kind`. For an instruction with targets, the place of the first one in `targets` of the function.
        uint32_t reference = 0;
        position_number position = no_position;
        uint16_t operand_count = 0;
        opcode operation = opcode::constant;
        /// The type of the operands, or of the value in memory. For a conversion, the type of the result.
        bytecode_type type = bytecode_type::i8;
        uint8_t result_count = 0;

        bool operator==(const instruction &) const = default;
    };

    static_assert(sizeof(instruction) == 32, "Two instructions must fit in a cache line.");
} // shade

#endif //SHADE_INSTRUCTION_HPP
