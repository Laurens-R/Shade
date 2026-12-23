//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_CONVERSION_INSTRUCTIONS_HPP
#define SHADE_CONVERSION_INSTRUCTIONS_HPP

#include <array>
#include <optional>
#include <string>

#include "../bytecode_number.hpp"
#include "../bytecode_type.hpp"
#include "../instruction_writer.hpp"
#include "../opcode.hpp"
#include "../opcode_properties.hpp"
#include "../typed_instruction.hpp"

namespace shade {
    /// Conversions of a value to another type. The type of the instruction is that of its result. See /docs/compiler/code-generation/bytecode.md#conversions.
    class conversion_instructions {
        private:
            instruction_writer &p_writer;

            register_number write_conversion(opcode operation, register_number value, bytecode_type type);

            static std::optional<std::string> check_extension(bytecode_type from, bytecode_type to);
            static std::optional<std::string> check_unsigned_extension(bytecode_type from, bytecode_type to);
            static std::optional<std::string> check_truncation(bytecode_type from, bytecode_type to);
            static std::optional<std::string> check_integer_to_float(bytecode_type from, bytecode_type to);
            static std::optional<std::string> check_float_to_integer(bytecode_type from, bytecode_type to);
            /// For an instruction that only converts between two fixed types.
            static std::optional<std::string> check_fixed_types(bytecode_type from, bytecode_type to, bytecode_type expected_from, bytecode_type expected_to);

        public:
            static constexpr std::array properties = {
                opcode_properties{.operation = opcode::extend_signed, .name = "extend_signed", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::extend_unsigned, .name = "extend_unsigned", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::truncate, .name = "truncate", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::signed_to_float, .name = "signed_to_float", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::unsigned_to_float, .name = "unsigned_to_float", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::float_to_signed, .name = "float_to_signed", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::float_to_unsigned, .name = "float_to_unsigned", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::float_extend, .name = "float_extend", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::float_truncate, .name = "float_truncate", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::integer_to_address, .name = "integer_to_address", .operand_count = 1, .results = result_rule::one}
            };

            explicit conversion_instructions(instruction_writer &writer);

            register_number extend_signed(register_number value, bytecode_type type);
            register_number extend_unsigned(register_number value, bytecode_type type);
            register_number truncate(register_number value, bytecode_type type);
            register_number signed_to_float(register_number value, bytecode_type type);
            register_number unsigned_to_float(register_number value, bytecode_type type);
            register_number float_to_signed(register_number value, bytecode_type type);
            register_number float_to_unsigned(register_number value, bytecode_type type);
            register_number float_extend(register_number value);
            register_number float_truncate(register_number value);
            register_number integer_to_address(register_number value);

            /// Returns the error if the types of the operands and the result do not fit the instruction.
            static std::optional<std::string> check_types(const typed_instruction &instruction);
    };
} // shade

#endif //SHADE_CONVERSION_INSTRUCTIONS_HPP
