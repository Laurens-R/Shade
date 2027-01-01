//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "simd_lowering.hpp"

#include <cstdint>
#include <optional>
#include <variant>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/opcode.hpp>

#include "../../../backend_exception.hpp"
#include "../machine/comparison_kind.hpp"
#include "../machine/machine_constant.hpp"
#include "../machine/machine_register.hpp"
#include "../machine/simd_element.hpp"
#include "../machine/simd_operations.hpp"
#include "register_types.hpp"

namespace shade {
    namespace {
        using unary_operation = void (simd_operations::*)(simd_element, machine_register, machine_register) const;
        using binary_operation = void (simd_operations::*)(simd_element, machine_register, machine_register, machine_register) const;
        //these do the same for every kind of element
        using unary_bit_operation = void (simd_operations::*)(machine_register, machine_register) const;
        using binary_bit_operation = void (simd_operations::*)(machine_register, machine_register, machine_register) const;

        /// The operation for an instruction that only has registers. Empty for every other one.
        using register_operation = std::variant<std::monostate, unary_operation, binary_operation, unary_bit_operation, binary_bit_operation, integer_comparison, float_comparison>;

        register_operation find_operation(const opcode operation) {
            switch (operation) {
                case opcode::simd_negate: return &simd_operations::negate;
                case opcode::simd_absolute: return &simd_operations::absolute;
                case opcode::simd_float_negate: return &simd_operations::negate;
                case opcode::simd_float_absolute: return &simd_operations::absolute;
                case opcode::simd_float_square_root: return &simd_operations::square_root;
                case opcode::simd_float_floor: return &simd_operations::floor;
                case opcode::simd_float_ceiling: return &simd_operations::ceiling;
                case opcode::simd_float_truncate: return &simd_operations::truncate;
                case opcode::simd_float_round: return &simd_operations::round;
                case opcode::simd_sum: return &simd_operations::sum;
                case opcode::simd_float_sum: return &simd_operations::sum;
                case opcode::simd_add: return &simd_operations::add;
                case opcode::simd_subtract: return &simd_operations::subtract;
                case opcode::simd_multiply: return &simd_operations::multiply;
                case opcode::simd_min_signed: return &simd_operations::min_signed;
                case opcode::simd_min_unsigned: return &simd_operations::min_unsigned;
                case opcode::simd_max_signed: return &simd_operations::max_signed;
                case opcode::simd_max_unsigned: return &simd_operations::max_unsigned;
                case opcode::simd_float_add: return &simd_operations::add;
                case opcode::simd_float_subtract: return &simd_operations::subtract;
                case opcode::simd_float_multiply: return &simd_operations::multiply;
                case opcode::simd_float_divide: return &simd_operations::divide;
                case opcode::simd_float_min: return &simd_operations::float_min;
                case opcode::simd_float_max: return &simd_operations::float_max;
                case opcode::simd_not: return &simd_operations::bitwise_not;
                case opcode::simd_any: return &simd_operations::any;
                case opcode::simd_all: return &simd_operations::all;
                case opcode::simd_signed_to_float: return &simd_operations::signed_to_float;
                case opcode::simd_unsigned_to_float: return &simd_operations::unsigned_to_float;
                case opcode::simd_float_to_signed: return &simd_operations::float_to_signed;
                case opcode::simd_float_to_unsigned: return &simd_operations::float_to_unsigned;
                case opcode::simd_and: return &simd_operations::bitwise_and;
                case opcode::simd_or: return &simd_operations::bitwise_or;
                case opcode::simd_xor: return &simd_operations::bitwise_xor;
                case opcode::simd_equal: return integer_comparison::equal;
                case opcode::simd_not_equal: return integer_comparison::not_equal;
                case opcode::simd_less_signed: return integer_comparison::less_signed;
                case opcode::simd_less_equal_signed: return integer_comparison::less_equal_signed;
                case opcode::simd_less_unsigned: return integer_comparison::less_unsigned;
                case opcode::simd_less_equal_unsigned: return integer_comparison::less_equal_unsigned;
                case opcode::simd_float_equal: return float_comparison::equal;
                case opcode::simd_float_not_equal: return float_comparison::not_equal;
                case opcode::simd_float_less: return float_comparison::less;
                case opcode::simd_float_less_equal: return float_comparison::less_equal;
                default: return {};
            }
        }
    }

    void simd_lowering::lower_value(lowering_context &context, const instruction &instruction) {
        const auto &simd = context.code.simd;
        const auto element = get_simd_element(instruction.type);
        const auto index = static_cast<uint32_t>(instruction.fixed_value);
        const auto result = context.get_result(instruction);

        switch (instruction.operation) {
            case opcode::simd_splat:
                if (const auto constant = context.find_constant(instruction, 0)) {
                    simd.splat(element, result, *constant);
                } else {
                    simd.splat(element, result, context.get_operand(instruction, 0));
                }

                break;
            case opcode::simd_extract:
                simd.extract(element, result, context.get_operand(instruction, 0), index);
                break;
            case opcode::simd_insert:
                simd.insert(element, result, context.get_operand(instruction, 0), index, context.get_operand(instruction, 1));
                break;
            case opcode::simd_reinterpret:
                context.code.values.copy(result, context.get_operand(instruction, 0));
                break;
            case opcode::simd_shuffle:
                simd.shuffle(element, result, context.get_operand(instruction, 0), context.get_operand(instruction, 1), context.program.program.simd_rows.get(create_number<simd_data_number>(instruction.reference)));
                break;
            case opcode::simd_select:
                simd.select(context.get_operand(instruction, 0), {.result = result, .if_true = context.get_operand(instruction, 1), .if_false = context.get_operand(instruction, 2)});
                break;
            default:
                throw backend_exception("The instruction belongs to another domain.");
        }
    }

    void simd_lowering::lower_shift(lowering_context &context, const instruction &instruction) {
        const auto &simd = context.code.simd;
        const auto element = get_simd_element(instruction.type);
        const auto result = context.get_result(instruction);
        const auto value = context.get_operand(instruction, 0);

        const auto shift = [&](const auto positions) {
            if (instruction.operation == opcode::simd_shift_left) {
                simd.shift_left(element, result, value, positions);
            } else if (instruction.operation == opcode::simd_shift_right_signed) {
                simd.shift_right_signed(element, result, value, positions);
            } else {
                simd.shift_right_unsigned(element, result, value, positions);
            }
        };

        if (const auto constant = context.find_constant(instruction, 1)) {
            shift(*constant);
        } else {
            shift(context.get_operand(instruction, 1));
        }
    }

    void simd_lowering::lower(lowering_context &context, const instruction &instruction) {
        switch (instruction.operation) {
            case opcode::simd_constant:
                //always a known value, which the instructions that use it make themselves
                return;
            case opcode::simd_shift_left:
            case opcode::simd_shift_right_signed:
            case opcode::simd_shift_right_unsigned:
                lower_shift(context, instruction);
                return;
            default:
                break;
        }

        const auto operation = find_operation(instruction.operation);

        if (std::holds_alternative<std::monostate>(operation)) {
            lower_value(context, instruction);
            return;
        }

        const auto &simd = context.code.simd;
        const auto element = get_simd_element(instruction.type);
        const auto result = context.get_result(instruction);
        const auto left = context.get_operand(instruction, 0);

        if (const auto *const unary = std::get_if<unary_operation>(&operation)) {
            (simd.**unary)(element, result, left);
        } else if (const auto *const unary_bits = std::get_if<unary_bit_operation>(&operation)) {
            (simd.**unary_bits)(result, left);
        } else if (const auto *const binary = std::get_if<binary_operation>(&operation)) {
            (simd.**binary)(element, result, left, context.get_operand(instruction, 1));
        } else if (const auto *const binary_bits = std::get_if<binary_bit_operation>(&operation)) {
            (simd.**binary_bits)(result, left, context.get_operand(instruction, 1));
        } else if (const auto *const integer_kind = std::get_if<integer_comparison>(&operation)) {
            simd.compare(*integer_kind, element, result, left, context.get_operand(instruction, 1));
        } else {
            simd.compare(std::get<float_comparison>(operation), element, result, left, context.get_operand(instruction, 1));
        }
    }
} // shade
