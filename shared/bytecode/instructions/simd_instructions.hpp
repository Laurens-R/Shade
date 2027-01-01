//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_SIMD_INSTRUCTIONS_HPP
#define SHADE_SIMD_INSTRUCTIONS_HPP

#include <array>
#include <cstdint>
#include <optional>
#include <span>
#include <string>

#include "../bytecode_number.hpp"
#include "../bytecode_type.hpp"
#include "../instruction.hpp"
#include "../instruction_writer.hpp"
#include "../opcode.hpp"
#include "../opcode_properties.hpp"
#include "../typed_instruction.hpp"

namespace shade {
    /// Everything for SIMD values. See /docs/compiler/code-generation/simd.md#instructions.
    class simd_instructions {
        private:
            instruction_writer &p_writer;

            register_number write(const instruction &instruction, std::span<const register_number> operands, bytecode_type result_type);
            /// The result has the type of the value.
            register_number write_unary(opcode operation, register_number value);
            /// The result has the type of the left value.
            register_number write_binary(opcode operation, register_number left, register_number right);
            register_number write_comparison(opcode operation, register_number left, register_number right);

            /// Returns the error if the instruction does not exist for values with this element.
            static std::optional<std::string> check_element(opcode operation, bytecode_type element);
            /// The index or the row of SIMD data.
            static std::optional<std::string> check_fixed_value(const typed_instruction &instruction);
            static std::optional<std::string> check_operands(const typed_instruction &instruction);
            static std::optional<std::string> check_result(const typed_instruction &instruction);

        public:
            static constexpr std::array properties = {
                opcode_properties{.operation = opcode::simd_constant, .name = "simd_constant", .operand_count = 0, .results = result_rule::one, .reference = reference_kind::simd_data, .has_type = true},
                opcode_properties{.operation = opcode::simd_splat, .name = "simd_splat", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_extract, .name = "simd_extract", .operand_count = 1, .results = result_rule::one, .fixed_value_index = 1, .has_type = true},
                opcode_properties{.operation = opcode::simd_insert, .name = "simd_insert", .operand_count = 2, .results = result_rule::one, .fixed_value_index = 1, .has_type = true},
                opcode_properties{.operation = opcode::simd_reinterpret, .name = "simd_reinterpret", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_shuffle, .name = "simd_shuffle", .operand_count = 2, .results = result_rule::one, .reference = reference_kind::simd_data, .has_type = true},
                opcode_properties{.operation = opcode::simd_add, .name = "simd_add", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_subtract, .name = "simd_subtract", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_multiply, .name = "simd_multiply", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_negate, .name = "simd_negate", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_and, .name = "simd_and", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_or, .name = "simd_or", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_xor, .name = "simd_xor", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_not, .name = "simd_not", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_shift_left, .name = "simd_shift_left", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_shift_right_signed, .name = "simd_shift_right_signed", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_shift_right_unsigned, .name = "simd_shift_right_unsigned", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_min_signed, .name = "simd_min_signed", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_min_unsigned, .name = "simd_min_unsigned", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_max_signed, .name = "simd_max_signed", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_max_unsigned, .name = "simd_max_unsigned", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_absolute, .name = "simd_absolute", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_float_add, .name = "simd_float_add", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_float_subtract, .name = "simd_float_subtract", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_float_multiply, .name = "simd_float_multiply", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_float_divide, .name = "simd_float_divide", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_float_negate, .name = "simd_float_negate", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_float_min, .name = "simd_float_min", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_float_max, .name = "simd_float_max", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_float_absolute, .name = "simd_float_absolute", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_float_square_root, .name = "simd_float_square_root", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_float_floor, .name = "simd_float_floor", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_float_ceiling, .name = "simd_float_ceiling", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_float_truncate, .name = "simd_float_truncate", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_float_round, .name = "simd_float_round", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_sum, .name = "simd_sum", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_float_sum, .name = "simd_float_sum", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_equal, .name = "simd_equal", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_not_equal, .name = "simd_not_equal", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_less_signed, .name = "simd_less_signed", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_less_equal_signed, .name = "simd_less_equal_signed", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_less_unsigned, .name = "simd_less_unsigned", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_less_equal_unsigned, .name = "simd_less_equal_unsigned", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_float_equal, .name = "simd_float_equal", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_float_not_equal, .name = "simd_float_not_equal", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_float_less, .name = "simd_float_less", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_float_less_equal, .name = "simd_float_less_equal", .operand_count = 2, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_select, .name = "simd_select", .operand_count = 3, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_any, .name = "simd_any", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_all, .name = "simd_all", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_signed_to_float, .name = "simd_signed_to_float", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_unsigned_to_float, .name = "simd_unsigned_to_float", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_float_to_signed, .name = "simd_float_to_signed", .operand_count = 1, .results = result_rule::one, .has_type = true},
                opcode_properties{.operation = opcode::simd_float_to_unsigned, .name = "simd_float_to_unsigned", .operand_count = 1, .results = result_rule::one, .has_type = true}
            };

            explicit simd_instructions(instruction_writer &writer);

            /// The 16 or 32 bytes of the value, with the lowest byte of each element first.
            register_number constant(bytecode_type type, std::span<const uint8_t> bytes);
            /// Every element gets the number.
            register_number splat(bytecode_type type, register_number number);
            register_number extract(register_number value, uint32_t index);
            /// The value, with the number at the index.
            register_number insert(register_number value, uint32_t index, register_number number);
            register_number reinterpret(register_number value, bytecode_type type);
            /// Has one position for each element of the result. Those of the right value follow those of the left one, and both can be the same register.
            register_number shuffle(register_number left, register_number right, std::span<const uint8_t> positions);

            register_number add(register_number left, register_number right);
            register_number subtract(register_number left, register_number right);
            register_number multiply(register_number left, register_number right);
            register_number negate(register_number value);
            register_number bitwise_and(register_number left, register_number right);
            register_number bitwise_or(register_number left, register_number right);
            register_number bitwise_xor(register_number left, register_number right);
            register_number bitwise_not(register_number value);
            //the number of positions is an `i32`
            register_number shift_left(register_number value, register_number positions);
            register_number shift_right_signed(register_number value, register_number positions);
            register_number shift_right_unsigned(register_number value, register_number positions);
            register_number min_signed(register_number left, register_number right);
            register_number min_unsigned(register_number left, register_number right);
            register_number max_signed(register_number left, register_number right);
            register_number max_unsigned(register_number left, register_number right);
            register_number absolute(register_number value);
            register_number float_add(register_number left, register_number right);
            register_number float_subtract(register_number left, register_number right);
            register_number float_multiply(register_number left, register_number right);
            register_number float_divide(register_number left, register_number right);
            register_number float_negate(register_number value);
            register_number float_min(register_number left, register_number right);
            register_number float_max(register_number left, register_number right);
            register_number float_absolute(register_number value);
            register_number float_square_root(register_number value);
            register_number float_floor(register_number value);
            register_number float_ceiling(register_number value);
            register_number float_truncate(register_number value);
            register_number float_round(register_number value);
            register_number sum(register_number value);
            register_number float_sum(register_number value);

            //a comparison gives a mask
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
            /// Chooses for each bit: that of the first value where the mask has a 1.
            register_number select(register_number mask, register_number if_true, register_number if_false);
            register_number any(register_number value);
            register_number all(register_number value);

            //between elements of `i32` and `f32`
            register_number signed_to_float(register_number value);
            register_number unsigned_to_float(register_number value);
            register_number float_to_signed(register_number value);
            register_number float_to_unsigned(register_number value);

            /// Returns the error if the types of the operands and the result do not fit the instruction.
            static std::optional<std::string> check_types(const typed_instruction &instruction);
    };
} // shade

#endif //SHADE_SIMD_INSTRUCTIONS_HPP
