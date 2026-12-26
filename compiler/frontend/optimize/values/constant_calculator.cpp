//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include "constant_calculator.hpp"

#include <array>
#include <bit>
#include <cmath>
#include <cstddef>
#include <limits>

#include <shared/bytecode/opcode.hpp>

namespace shade {
    namespace {
        constexpr size_t maximum_operand_count = 2;

        constexpr size_t get_bit_count(const bytecode_type type) {
            return get_size(type) * 8;
        }

        /// Keeps the bits that belong to the type.
        constexpr uint64_t limit_to_type(const uint64_t value, const bytecode_type type) {
            return value & (std::numeric_limits<uint64_t>::max() >> (64 - get_bit_count(type)));
        }

        constexpr int64_t read_signed(const uint64_t value, const bytecode_type type) {
            const size_t unused_bit_count = 64 - get_bit_count(type);

            return static_cast<int64_t>(value << unused_bit_count) >> unused_bit_count;
        }

        std::optional<uint64_t> divide(const opcode operation, const uint64_t left, const uint64_t right, const bytecode_type type) {
            if (right == 0) {
                return std::nullopt;
            }

            const auto signed_left = read_signed(left, type);
            const auto signed_right = read_signed(right, type);

            switch (operation) {
                case opcode::divide_signed:
                    //the smallest number divided by -1 wraps around, which C++ does not define
                    return signed_right == -1 ? 0 - left : static_cast<uint64_t>(signed_left / signed_right);
                case opcode::remainder_signed:
                    return signed_right == -1 ? 0 : static_cast<uint64_t>(signed_left % signed_right);
                case opcode::divide_unsigned:
                    return left / right;
                case opcode::remainder_unsigned:
                    return left % right;
                default:
                    return std::nullopt;
            }
        }

        /// The result can have bits outside the type.
        std::optional<uint64_t> calculate_integer(const opcode operation, const uint64_t left, const uint64_t right, const bytecode_type type) {
            const uint64_t shift_count = right & (get_bit_count(type) - 1);

            switch (operation) {
                case opcode::add: return left + right;
                case opcode::subtract: return left - right;
                case opcode::multiply: return left * right;
                case opcode::negate: return 0 - left;
                case opcode::bitwise_and: return left & right;
                case opcode::bitwise_or: return left | right;
                case opcode::bitwise_xor: return left ^ right;
                case opcode::bitwise_not: return ~left;
                case opcode::shift_left: return left << shift_count;
                case opcode::shift_right_signed: return static_cast<uint64_t>(read_signed(left, type) >> shift_count);
                case opcode::shift_right_unsigned: return left >> shift_count;
                default: return divide(operation, left, right, type);
            }
        }

        std::optional<bool> compare_integers(const opcode operation, const uint64_t left, const uint64_t right, const bytecode_type type) {
            switch (operation) {
                case opcode::equal: return left == right;
                case opcode::not_equal: return left != right;
                case opcode::less_signed: return read_signed(left, type) < read_signed(right, type);
                case opcode::less_equal_signed: return read_signed(left, type) <= read_signed(right, type);
                case opcode::less_unsigned: return left < right;
                case opcode::less_equal_unsigned: return left <= right;
                case opcode::logical_not: return left == 0;
                default: return std::nullopt;
            }
        }

        template <typename number>
        number read_float(const uint64_t bits) {
            if constexpr (sizeof(number) == sizeof(uint32_t)) {
                return std::bit_cast<number>(static_cast<uint32_t>(bits));
            } else {
                return std::bit_cast<number>(bits);
            }
        }

        template <typename number>
        std::optional<uint64_t> write_float(const number value) {
            //the bits of a NaN differ for each processor
            if (std::isnan(value)) {
                return std::nullopt;
            }

            if constexpr (sizeof(number) == sizeof(uint32_t)) {
                return std::bit_cast<uint32_t>(value);
            } else {
                return std::bit_cast<uint64_t>(value);
            }
        }

        std::optional<uint64_t> write_float(const auto value, const bytecode_type type) {
            return type == bytecode_type::f32 ? write_float(static_cast<float>(value)) : write_float(static_cast<double>(value));
        }

        std::optional<uint64_t> convert_to_integer(const double value, const bytecode_type type, const bool is_signed) {
            if (std::isnan(value)) {
                return 0;
            }

            //exactly halfway becomes the even one, as in the machine code
            const double rounded = std::nearbyint(value);
            //the first number that does not fit is a power of two, and so always exact
            const double end = std::ldexp(1.0, static_cast<int>(get_bit_count(type)) - (is_signed ? 1 : 0));
            const uint64_t largest = std::numeric_limits<uint64_t>::max() >> (64 - get_bit_count(type) + (is_signed ? 1 : 0));

            if (rounded >= end) {
                return largest;
            }

            if (is_signed) {
                return limit_to_type(rounded <= -end ? largest + 1 : static_cast<uint64_t>(static_cast<int64_t>(rounded)), type);
            }

            return rounded <= 0 ? 0 : static_cast<uint64_t>(rounded);
        }

        template <typename number>
        std::optional<uint64_t> calculate_float(const instruction &instruction, const number left, const number right) {
            switch (instruction.operation) {
                case opcode::float_add: return write_float(static_cast<number>(left + right));
                case opcode::float_subtract: return write_float(static_cast<number>(left - right));
                case opcode::float_multiply: return write_float(static_cast<number>(left * right));
                case opcode::float_divide: return write_float(static_cast<number>(left / right));
                case opcode::float_remainder: return write_float(std::fmod(left, right));
                case opcode::float_negate: return write_float(static_cast<number>(-left));
                case opcode::float_equal: return left == right ? 1 : 0;
                case opcode::float_not_equal: return left != right ? 1 : 0;
                case opcode::float_less: return left < right ? 1 : 0;
                case opcode::float_less_equal: return left <= right ? 1 : 0;
                case opcode::float_to_signed: return convert_to_integer(left, instruction.type, true);
                case opcode::float_to_unsigned: return convert_to_integer(left, instruction.type, false);
                case opcode::float_extend:
                case opcode::float_truncate: return write_float(left, instruction.type);
                default: return std::nullopt;
            }
        }
    }

    std::optional<uint64_t> constant_calculator::calculate(const instruction &instruction, const std::span<const uint64_t> operands, const bytecode_type operand_type) {
        const uint64_t left = operands[0];
        const uint64_t right = operands.size() > 1 ? operands[1] : 0;

        if (operand_type == bytecode_type::f32) {
            return calculate_float(instruction, read_float<float>(left), read_float<float>(right));
        }

        if (operand_type == bytecode_type::f64) {
            return calculate_float(instruction, read_float<double>(left), read_float<double>(right));
        }

        if (const auto result = compare_integers(instruction.operation, left, right, operand_type)) {
            return *result ? 1 : 0;
        }

        switch (instruction.operation) {
            case opcode::extend_signed:
                return limit_to_type(static_cast<uint64_t>(read_signed(left, operand_type)), instruction.type);
            case opcode::extend_unsigned:
            case opcode::integer_to_address:
                return left;
            case opcode::truncate:
                return limit_to_type(left, instruction.type);
            case opcode::signed_to_float:
                return write_float(read_signed(left, operand_type), instruction.type);
            case opcode::unsigned_to_float:
                return write_float(left, instruction.type);
            default:
                break;
        }

        const auto result = calculate_integer(instruction.operation, left, right, operand_type);

        return result ? std::optional(limit_to_type(*result, operand_type)) : std::nullopt;
    }

    bool constant_calculator::simplify(value_context &context, instruction &instruction) {
        const auto operands = context.get_operands(instruction);

        if (operands.empty() || operands.size() > maximum_operand_count || instruction.result_count != 1) {
            return false;
        }

        std::array<uint64_t, maximum_operand_count> values{};

        for (size_t index = 0; index < operands.size(); ++index) {
            const auto value = context.find_constant(operands[index]);

            if (!value) {
                return false;
            }

            values[index] = *value;
        }

        const auto result = calculate(instruction, std::span(values).first(operands.size()), context.get_type(operands[0]));

        if (!result) {
            return false;
        }

        context.make_constant(instruction, context.get_type(instruction.result), *result);

        return true;
    }
} // shade
