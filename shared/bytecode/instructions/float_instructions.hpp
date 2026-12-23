//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_FLOAT_INSTRUCTIONS_HPP
#define SHADE_FLOAT_INSTRUCTIONS_HPP

#include <array>
#include <optional>
#include <string>

#include "../bytecode_number.hpp"
#include "../instruction_writer.hpp"
#include "../opcode.hpp"
#include "../opcode_properties.hpp"
#include "../typed_instruction.hpp"

namespace shade {
    /// Calculations with floating-point numbers. See /docs/compiler/code-generation/bytecode.md#floating-point.
    class float_instructions {
        private:
            instruction_writer &p_writer;

            register_number write_binary(opcode operation, register_number left, register_number right);

        public:
            static constexpr std::array properties = {
                opcode_properties{.operation = opcode::float_add, .name = "float_add", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::float_subtract, .name = "float_subtract", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::float_multiply, .name = "float_multiply", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::float_divide, .name = "float_divide", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::float_remainder, .name = "float_remainder", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::float_negate, .name = "float_negate", .operand_count = 1, .results = result_rule::one, .has_type = true}
            };

            explicit float_instructions(instruction_writer &writer);

            register_number add(register_number left, register_number right);
            register_number subtract(register_number left, register_number right);
            register_number multiply(register_number left, register_number right);
            register_number divide(register_number left, register_number right);
            register_number remainder(register_number left, register_number right);
            register_number negate(register_number value);

            /// Returns the error if the types of the operands and the result do not fit the instruction.
            static std::optional<std::string> check_types(const typed_instruction &instruction);
    };
} // shade

#endif //SHADE_FLOAT_INSTRUCTIONS_HPP
