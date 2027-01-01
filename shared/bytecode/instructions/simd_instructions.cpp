//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "simd_instructions.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <utility>

#include "../bytecode_program.hpp"
#include "../simd_data.hpp"
#include "../simd_shape.hpp"

namespace shade {
    simd_instructions::simd_instructions(instruction_writer &writer) : p_writer(writer) {
    }

    register_number simd_instructions::write(const instruction &instruction, const std::span<const register_number> operands, const bytecode_type result_type) {
        return p_writer.write_with_result(instruction, operands, result_type);
    }

    register_number simd_instructions::write_unary(const opcode operation, const register_number value) {
        const auto type = p_writer.get_type(value);

        return write({.operation = operation, .type = type}, std::array{value}, type);
    }

    register_number simd_instructions::write_binary(const opcode operation, const register_number left, const register_number right) {
        const auto type = p_writer.get_type(left);

        return write({.operation = operation, .type = type}, std::array{left, right}, type);
    }

    register_number simd_instructions::write_comparison(const opcode operation, const register_number left, const register_number right) {
        const auto type = p_writer.get_type(left);

        return write({.operation = operation, .type = type}, std::array{left, right}, get_simd_shape(type).mask);
    }

    register_number simd_instructions::constant(const bytecode_type type, const std::span<const uint8_t> bytes) {
        return write({.reference = std::to_underlying(p_writer.add_simd_data(bytes)), .operation = opcode::simd_constant, .type = type}, {}, type);
    }

    register_number simd_instructions::splat(const bytecode_type type, const register_number number) {
        return write({.operation = opcode::simd_splat, .type = type}, std::array{number}, type);
    }

    register_number simd_instructions::extract(const register_number value, const uint32_t index) {
        const auto type = p_writer.get_type(value);

        return write({.fixed_value = index, .operation = opcode::simd_extract, .type = type}, std::array{value}, get_simd_shape(type).element);
    }

    register_number simd_instructions::insert(const register_number value, const uint32_t index, const register_number number) {
        const auto type = p_writer.get_type(value);

        return write({.fixed_value = index, .operation = opcode::simd_insert, .type = type}, std::array{value, number}, type);
    }

    register_number simd_instructions::reinterpret(const register_number value, const bytecode_type type) {
        return write({.operation = opcode::simd_reinterpret, .type = type}, std::array{value}, type);
    }

    register_number simd_instructions::shuffle(const register_number left, const register_number right, const std::span<const uint8_t> positions) {
        const auto type = p_writer.get_type(left);

        return write({.reference = std::to_underlying(p_writer.add_simd_data(positions)), .operation = opcode::simd_shuffle, .type = type}, std::array{left, right}, type);
    }

    register_number simd_instructions::add(const register_number left, const register_number right) {
        return write_binary(opcode::simd_add, left, right);
    }

    register_number simd_instructions::subtract(const register_number left, const register_number right) {
        return write_binary(opcode::simd_subtract, left, right);
    }

    register_number simd_instructions::multiply(const register_number left, const register_number right) {
        return write_binary(opcode::simd_multiply, left, right);
    }

    register_number simd_instructions::negate(const register_number value) {
        return write_unary(opcode::simd_negate, value);
    }

    register_number simd_instructions::bitwise_and(const register_number left, const register_number right) {
        return write_binary(opcode::simd_and, left, right);
    }

    register_number simd_instructions::bitwise_or(const register_number left, const register_number right) {
        return write_binary(opcode::simd_or, left, right);
    }

    register_number simd_instructions::bitwise_xor(const register_number left, const register_number right) {
        return write_binary(opcode::simd_xor, left, right);
    }

    register_number simd_instructions::bitwise_not(const register_number value) {
        return write_unary(opcode::simd_not, value);
    }

    register_number simd_instructions::shift_left(const register_number value, const register_number positions) {
        return write_binary(opcode::simd_shift_left, value, positions);
    }

    register_number simd_instructions::shift_right_signed(const register_number value, const register_number positions) {
        return write_binary(opcode::simd_shift_right_signed, value, positions);
    }

    register_number simd_instructions::shift_right_unsigned(const register_number value, const register_number positions) {
        return write_binary(opcode::simd_shift_right_unsigned, value, positions);
    }

    register_number simd_instructions::min_signed(const register_number left, const register_number right) {
        return write_binary(opcode::simd_min_signed, left, right);
    }

    register_number simd_instructions::min_unsigned(const register_number left, const register_number right) {
        return write_binary(opcode::simd_min_unsigned, left, right);
    }

    register_number simd_instructions::max_signed(const register_number left, const register_number right) {
        return write_binary(opcode::simd_max_signed, left, right);
    }

    register_number simd_instructions::max_unsigned(const register_number left, const register_number right) {
        return write_binary(opcode::simd_max_unsigned, left, right);
    }

    register_number simd_instructions::absolute(const register_number value) {
        return write_unary(opcode::simd_absolute, value);
    }

    register_number simd_instructions::float_add(const register_number left, const register_number right) {
        return write_binary(opcode::simd_float_add, left, right);
    }

    register_number simd_instructions::float_subtract(const register_number left, const register_number right) {
        return write_binary(opcode::simd_float_subtract, left, right);
    }

    register_number simd_instructions::float_multiply(const register_number left, const register_number right) {
        return write_binary(opcode::simd_float_multiply, left, right);
    }

    register_number simd_instructions::float_divide(const register_number left, const register_number right) {
        return write_binary(opcode::simd_float_divide, left, right);
    }

    register_number simd_instructions::float_negate(const register_number value) {
        return write_unary(opcode::simd_float_negate, value);
    }

    register_number simd_instructions::float_min(const register_number left, const register_number right) {
        return write_binary(opcode::simd_float_min, left, right);
    }

    register_number simd_instructions::float_max(const register_number left, const register_number right) {
        return write_binary(opcode::simd_float_max, left, right);
    }

    register_number simd_instructions::float_absolute(const register_number value) {
        return write_unary(opcode::simd_float_absolute, value);
    }

    register_number simd_instructions::float_square_root(const register_number value) {
        return write_unary(opcode::simd_float_square_root, value);
    }

    register_number simd_instructions::float_floor(const register_number value) {
        return write_unary(opcode::simd_float_floor, value);
    }

    register_number simd_instructions::float_ceiling(const register_number value) {
        return write_unary(opcode::simd_float_ceiling, value);
    }

    register_number simd_instructions::float_truncate(const register_number value) {
        return write_unary(opcode::simd_float_truncate, value);
    }

    register_number simd_instructions::float_round(const register_number value) {
        return write_unary(opcode::simd_float_round, value);
    }

    register_number simd_instructions::sum(const register_number value) {
        const auto type = p_writer.get_type(value);

        return write({.operation = opcode::simd_sum, .type = type}, std::array{value}, get_simd_shape(type).element);
    }

    register_number simd_instructions::float_sum(const register_number value) {
        const auto type = p_writer.get_type(value);

        return write({.operation = opcode::simd_float_sum, .type = type}, std::array{value}, get_simd_shape(type).element);
    }

    register_number simd_instructions::equal(const register_number left, const register_number right) {
        return write_comparison(opcode::simd_equal, left, right);
    }

    register_number simd_instructions::not_equal(const register_number left, const register_number right) {
        return write_comparison(opcode::simd_not_equal, left, right);
    }

    register_number simd_instructions::less_signed(const register_number left, const register_number right) {
        return write_comparison(opcode::simd_less_signed, left, right);
    }

    register_number simd_instructions::less_equal_signed(const register_number left, const register_number right) {
        return write_comparison(opcode::simd_less_equal_signed, left, right);
    }

    register_number simd_instructions::less_unsigned(const register_number left, const register_number right) {
        return write_comparison(opcode::simd_less_unsigned, left, right);
    }

    register_number simd_instructions::less_equal_unsigned(const register_number left, const register_number right) {
        return write_comparison(opcode::simd_less_equal_unsigned, left, right);
    }

    register_number simd_instructions::float_equal(const register_number left, const register_number right) {
        return write_comparison(opcode::simd_float_equal, left, right);
    }

    register_number simd_instructions::float_not_equal(const register_number left, const register_number right) {
        return write_comparison(opcode::simd_float_not_equal, left, right);
    }

    register_number simd_instructions::float_less(const register_number left, const register_number right) {
        return write_comparison(opcode::simd_float_less, left, right);
    }

    register_number simd_instructions::float_less_equal(const register_number left, const register_number right) {
        return write_comparison(opcode::simd_float_less_equal, left, right);
    }

    register_number simd_instructions::select(const register_number mask, const register_number if_true, const register_number if_false) {
        const auto type = p_writer.get_type(if_true);

        return write({.operation = opcode::simd_select, .type = type}, std::array{mask, if_true, if_false}, type);
    }

    register_number simd_instructions::any(const register_number value) {
        return write({.operation = opcode::simd_any, .type = p_writer.get_type(value)}, std::array{value}, bytecode_type::boolean);
    }

    register_number simd_instructions::all(const register_number value) {
        return write({.operation = opcode::simd_all, .type = p_writer.get_type(value)}, std::array{value}, bytecode_type::boolean);
    }

    register_number simd_instructions::signed_to_float(const register_number value) {
        const auto type = p_writer.get_type(value) == bytecode_type::i32x4 ? bytecode_type::f32x4 : bytecode_type::f32x8;

        return write({.operation = opcode::simd_signed_to_float, .type = type}, std::array{value}, type);
    }

    register_number simd_instructions::unsigned_to_float(const register_number value) {
        const auto type = p_writer.get_type(value) == bytecode_type::i32x4 ? bytecode_type::f32x4 : bytecode_type::f32x8;

        return write({.operation = opcode::simd_unsigned_to_float, .type = type}, std::array{value}, type);
    }

    register_number simd_instructions::float_to_signed(const register_number value) {
        const auto type = p_writer.get_type(value) == bytecode_type::f32x4 ? bytecode_type::i32x4 : bytecode_type::i32x8;

        return write({.operation = opcode::simd_float_to_signed, .type = type}, std::array{value}, type);
    }

    register_number simd_instructions::float_to_unsigned(const register_number value) {
        const auto type = p_writer.get_type(value) == bytecode_type::f32x4 ? bytecode_type::i32x4 : bytecode_type::i32x8;

        return write({.operation = opcode::simd_float_to_unsigned, .type = type}, std::array{value}, type);
    }

    std::optional<std::string> simd_instructions::check_element(const opcode operation, const bytecode_type element) {
        switch (operation) {
            case opcode::simd_add:
            case opcode::simd_subtract:
            case opcode::simd_negate:
            case opcode::simd_and:
            case opcode::simd_or:
            case opcode::simd_xor:
            case opcode::simd_not:
            case opcode::simd_sum:
            case opcode::simd_equal:
            case opcode::simd_not_equal:
            case opcode::simd_less_signed:
            case opcode::simd_less_equal_signed:
            case opcode::simd_any:
            case opcode::simd_all:
                return is_integer(element) ? std::nullopt : std::optional<std::string>("The elements must be integers.");
            case opcode::simd_shift_left:
            case opcode::simd_shift_right_unsigned:
                return is_integer(element) && element != bytecode_type::i8 ? std::nullopt : std::optional<std::string>("The elements must be an i16, i32 or i64.");
            case opcode::simd_multiply:
            case opcode::simd_shift_right_signed:
                return element == bytecode_type::i16 || element == bytecode_type::i32 ? std::nullopt : std::optional<std::string>("The elements must be an i16 or i32.");
            case opcode::simd_min_signed:
            case opcode::simd_min_unsigned:
            case opcode::simd_max_signed:
            case opcode::simd_max_unsigned:
            case opcode::simd_absolute:
            case opcode::simd_less_unsigned:
            case opcode::simd_less_equal_unsigned:
                return is_integer(element) && element != bytecode_type::i64 ? std::nullopt : std::optional<std::string>("The elements must be an i8, i16 or i32.");
            case opcode::simd_float_add:
            case opcode::simd_float_subtract:
            case opcode::simd_float_multiply:
            case opcode::simd_float_divide:
            case opcode::simd_float_negate:
            case opcode::simd_float_min:
            case opcode::simd_float_max:
            case opcode::simd_float_absolute:
            case opcode::simd_float_square_root:
            case opcode::simd_float_floor:
            case opcode::simd_float_ceiling:
            case opcode::simd_float_truncate:
            case opcode::simd_float_round:
            case opcode::simd_float_sum:
            case opcode::simd_float_equal:
            case opcode::simd_float_not_equal:
            case opcode::simd_float_less:
            case opcode::simd_float_less_equal:
                return is_floating_point(element) ? std::nullopt : std::optional<std::string>("The elements must be floating-point numbers.");
            case opcode::simd_signed_to_float:
            case opcode::simd_unsigned_to_float:
                return element == bytecode_type::f32 ? std::nullopt : std::optional<std::string>("The elements of the result must be an f32.");
            case opcode::simd_float_to_signed:
            case opcode::simd_float_to_unsigned:
                return element == bytecode_type::i32 ? std::nullopt : std::optional<std::string>("The elements of the result must be an i32.");
            default:
                return std::nullopt;
        }
    }

    std::optional<std::string> simd_instructions::check_fixed_value(const typed_instruction &instruction) {
        const auto &current = instruction.current;
        const auto shape = get_simd_shape(current.type);

        switch (current.operation) {
            case opcode::simd_extract:
            case opcode::simd_insert:
                if (current.fixed_value >= shape.element_count) {
                    return std::format("The index must be less than {}.", shape.element_count);
                }

                return std::nullopt;
            case opcode::simd_constant:
                if (instruction.program.simd_rows.get(create_number<simd_data_number>(current.reference)).size() != shape.size) {
                    return std::format("The SIMD data must have {} bytes.", shape.size);
                }

                return std::nullopt;
            case opcode::simd_shuffle: {
                const auto &positions = instruction.program.simd_rows.get(create_number<simd_data_number>(current.reference));

                if (positions.size() != shape.element_count) {
                    return std::format("The SIMD data must have {} positions.", shape.element_count);
                }

                if (std::ranges::any_of(positions, [&shape](const uint8_t position) { return position >= 2 * shape.element_count; })) {
                    return std::format("Each position must be less than {}.", 2 * shape.element_count);
                }

                return std::nullopt;
            }
            default:
                return std::nullopt;
        }
    }

    std::optional<std::string> simd_instructions::check_operands(const typed_instruction &instruction) {
        const auto type = instruction.current.type;
        const auto shape = get_simd_shape(type);
        const auto get_type = [&instruction](const size_t index) { return instruction.get_operand_type(index); };
        const bool is_256_bits = type >= bytecode_type::i8x32;

        switch (instruction.current.operation) {
            case opcode::simd_constant:
                return std::nullopt;
            case opcode::simd_splat:
                return get_type(0) == shape.element ? std::nullopt : std::optional<std::string>("The operand must have the type of the elements.");
            case opcode::simd_insert:
                return get_type(0) == type && get_type(1) == shape.element ? std::nullopt : std::optional<std::string>("The operands must be a value with the type of the instruction, and a number with the type of its elements.");
            case opcode::simd_reinterpret:
                return is_simd(get_type(0)) && get_size(get_type(0)) == shape.size ? std::nullopt : std::optional<std::string>("The operand must be a SIMD value of the same size.");
            case opcode::simd_shift_left:
            case opcode::simd_shift_right_signed:
            case opcode::simd_shift_right_unsigned:
                return get_type(0) == type && get_type(1) == bytecode_type::i32 ? std::nullopt : std::optional<std::string>("The operands must be a value with the type of the instruction, and an i32.");
            case opcode::simd_select:
                return get_type(0) == shape.mask && get_type(1) == type && get_type(2) == type ? std::nullopt : std::optional<std::string>("The operands must be a mask for the type of the instruction, and two values with that type.");
            case opcode::simd_signed_to_float:
            case opcode::simd_unsigned_to_float:
                return get_type(0) == shape.mask ? std::nullopt : std::optional<std::string>("The operand must have as many elements of an i32.");
            case opcode::simd_float_to_signed:
            case opcode::simd_float_to_unsigned:
                return get_type(0) == (is_256_bits ? bytecode_type::f32x8 : bytecode_type::f32x4) ? std::nullopt : std::optional<std::string>("The operand must have as many elements of an f32.");
            default:
                for (size_t index = 0; index < instruction.current.operand_count; ++index) {
                    if (get_type(index) != type) {
                        return "The operands must have the type of the instruction.";
                    }
                }

                return std::nullopt;
        }
    }

    std::optional<std::string> simd_instructions::check_result(const typed_instruction &instruction) {
        const auto result = instruction.get_result_type();
        const auto shape = get_simd_shape(instruction.current.type);

        switch (instruction.current.operation) {
            case opcode::simd_extract:
            case opcode::simd_sum:
            case opcode::simd_float_sum:
                return result == shape.element ? std::nullopt : std::optional<std::string>("The result must have the type of the elements.");
            case opcode::simd_equal:
            case opcode::simd_not_equal:
            case opcode::simd_less_signed:
            case opcode::simd_less_equal_signed:
            case opcode::simd_less_unsigned:
            case opcode::simd_less_equal_unsigned:
            case opcode::simd_float_equal:
            case opcode::simd_float_not_equal:
            case opcode::simd_float_less:
            case opcode::simd_float_less_equal:
                return result == shape.mask ? std::nullopt : std::optional<std::string>("The result must be a mask for the type of the instruction.");
            case opcode::simd_any:
            case opcode::simd_all:
                return result == bytecode_type::boolean ? std::nullopt : std::optional<std::string>("The result must be a bool.");
            default:
                return result == instruction.current.type ? std::nullopt : std::optional<std::string>("The result must have the type of the instruction.");
        }
    }

    std::optional<std::string> simd_instructions::check_types(const typed_instruction &instruction) {
        const auto type = instruction.current.type;

        if (!is_simd(type)) {
            return "The type must be a SIMD type.";
        }

        if (auto error = check_element(instruction.current.operation, get_simd_shape(type).element)) {
            return error;
        }

        for (const auto check : {&check_fixed_value, &check_operands, &check_result}) {
            if (auto error = check(instruction)) {
                return error;
            }
        }

        return std::nullopt;
    }
} // shade
