//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_INTEGER_INSTRUCTIONS_HPP
#define SHADE_INTEGER_INSTRUCTIONS_HPP

#include <array>
#include <optional>
#include <string>

#include "../bytecode_number.hpp"
#include "../instruction_writer.hpp"
#include "../opcode.hpp"
#include "../opcode_properties.hpp"
#include "../typed_instruction.hpp"

namespace shade {
    /// Calculations with integers. See /docs/compiler/code-generation/bytecode.md#integers.
    class integer_instructions {
        private:
            instruction_writer &p_writer;

            register_number write_unary(opcode operation, register_number value);
            register_number write_binary(opcode operation, register_number left, register_number right);

        public:
            static constexpr std::array properties = {
                opcode_properties{.operation = opcode::add, .name = "add", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::subtract, .name = "subtract", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::multiply, .name = "multiply", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::negate, .name = "negate", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::divide_signed, .name = "divide_signed", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::divide_unsigned, .name = "divide_unsigned", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::remainder_signed, .name = "remainder_signed", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::remainder_unsigned, .name = "remainder_unsigned", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::bitwise_and, .name = "bitwise_and", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::bitwise_or, .name = "bitwise_or", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::bitwise_xor, .name = "bitwise_xor", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::bitwise_not, .name = "bitwise_not", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::shift_left, .name = "shift_left", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::shift_right_signed, .name = "shift_right_signed", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::shift_right_unsigned, .name = "shift_right_unsigned", .operand_count = 2, .results = result_rule::one, .has_type = true}
            };

            explicit integer_instructions(instruction_writer &writer);

            register_number add(register_number left, register_number right);
            register_number subtract(register_number left, register_number right);
            register_number multiply(register_number left, register_number right);
            register_number negate(register_number value);
            register_number divide_signed(register_number left, register_number right);
            register_number divide_unsigned(register_number left, register_number right);
            register_number remainder_signed(register_number left, register_number right);
            register_number remainder_unsigned(register_number left, register_number right);
            register_number bitwise_and(register_number left, register_number right);
            register_number bitwise_or(register_number left, register_number right);
            register_number bitwise_xor(register_number left, register_number right);
            register_number bitwise_not(register_number value);
            register_number shift_left(register_number value, register_number count);
            register_number shift_right_signed(register_number value, register_number count);
            register_number shift_right_unsigned(register_number value, register_number count);

            /// Returns the error if the types of the operands and the result do not fit the instruction.
            static std::optional<std::string> check_types(const typed_instruction &instruction);
    };
} // shade

#endif //SHADE_INTEGER_INSTRUCTIONS_HPP
