//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_COMPARISON_INSTRUCTIONS_HPP
#define SHADE_COMPARISON_INSTRUCTIONS_HPP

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
    /// Comparisons, which give a `bool`, and `select`, which uses one. The type of the instruction is that of the values. See /docs/compiler/code-generation/bytecode.md#comparisons.
    class comparison_instructions {
        private:
            instruction_writer &p_writer;

            register_number write_binary(opcode operation, register_number left, register_number right);

            /// Returns the error if the instruction cannot compare values of this type.
            static std::optional<std::string> check_compared_type(opcode operation, bytecode_type type);

            static std::optional<std::string> check_select(const typed_instruction &instruction);

        public:
            static constexpr std::array properties = {
                opcode_properties{.operation = opcode::equal, .name = "equal", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::not_equal, .name = "not_equal", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::less_signed, .name = "less_signed", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::less_equal_signed, .name = "less_equal_signed", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::less_unsigned, .name = "less_unsigned", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::less_equal_unsigned, .name = "less_equal_unsigned", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::float_equal, .name = "float_equal", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::float_not_equal, .name = "float_not_equal", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::float_less, .name = "float_less", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::float_less_equal, .name = "float_less_equal", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::logical_not, .name = "logical_not", .operand_count = 1, .results = result_rule::one},
                opcode_properties{.operation = opcode::select, .name = "select", .operand_count = 3, .results = result_rule::one, .has_type = true}
            };

            explicit comparison_instructions(instruction_writer &writer);

            register_number equal(register_number left, register_number right);
            register_number not_equal(register_number left, register_number right);
            register_number less_signed(register_number left, register_number right);
            register_number less_equal_signed(register_number left, register_number right);
            register_number less_unsigned(register_number left, register_number right);
            register_number less_equal_unsigned(register_number left, register_number right);
            register_number float_equal(register_number left, register_number right);
            register_number float_not_equal(register_number left, register_number right);
            register_number float_less(register_number left, register_number right);
            register_number float_less_equal(register_number left, register_number right);
            register_number logical_not(register_number value);
            /// Gives the first value if the condition is true, and otherwise the second one.
            register_number select(register_number condition, register_number if_true, register_number if_false);

            /// Returns the error if the types of the operands and the result do not fit the instruction.
            static std::optional<std::string> check_types(const typed_instruction &instruction);
    };
} // shade

#endif //SHADE_COMPARISON_INSTRUCTIONS_HPP
