//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "bitwise_emitter.hpp"

#include <shared/bytecode/bytecode_type.hpp>

#include "../../ast/ast_node.hpp"
#include "../../compiler_exception.hpp"
#include "../function_context.hpp"
#include "../type_translator.hpp"

namespace shade {
    bitwise_emitter::bitwise_emitter(function_context &context) : p_context(context) {
    }

    register_number bitwise_emitter::convert_position_count(const register_number count, const bytecode_type target_type) {
        auto &builder = p_context.builder;
        const auto count_type = builder.get_type(count);

        if (count_type == target_type) {
            return count;
        }

        return get_size(count_type) < get_size(target_type) ? builder.conversions.extend_unsigned(count, target_type) : builder.conversions.truncate(count, target_type);
    }

    register_number bitwise_emitter::emit(const ast_node &node) {
        if (node.is_unary_operation) {
            auto &builder = p_context.builder;
            const auto value = p_context.expressions.emit_register(node.get_child_node(1));

            return is_simd(builder.get_type(value)) ? builder.simd.bitwise_not(value) : builder.integers.bitwise_not(value);
        }

        const auto left = p_context.expressions.emit_register(node.get_child_node(0));
        const auto right = p_context.expressions.emit_register(node.get_child_node(1));

        return calculate(get_operation_from_spelling(node.value), left, right, *node.related_type_expression);
    }

    register_number bitwise_emitter::calculate(const ops_and_actions operation, const register_number left, const register_number right, const type_expression &type) {
        const auto register_type = type_translator::get_value_type(type);
        const bool is_signed = type_translator::is_signed(type);

        return is_simd(register_type) ? calculate_simd(operation, left, right, is_signed) : calculate_integers(operation, left, right, register_type, is_signed);
    }

    register_number bitwise_emitter::calculate_integers(const ops_and_actions operation, const register_number left, const register_number right, const bytecode_type type, const bool is_signed) {
        auto &integers = p_context.builder.integers;

        switch (operation) {
            case ops_and_actions::bitwise_and: return integers.bitwise_and(left, right);
            case ops_and_actions::bitwise_or: return integers.bitwise_or(left, right);
            case ops_and_actions::bitwise_xor: return integers.bitwise_xor(left, right);
            case ops_and_actions::bitwise_left_shift: return integers.shift_left(left, convert_position_count(right, type));
            case ops_and_actions::bitwise_right_shift: {
                const auto count = convert_position_count(right, type);
                return is_signed ? integers.shift_right_signed(left, count) : integers.shift_right_unsigned(left, count);
            }
            default: throw compiler_exception("bitwise_emitter: this is not a bitwise operation with two operands.");
        }
    }

    register_number bitwise_emitter::calculate_simd(const ops_and_actions operation, const register_number left, const register_number right, const bool is_signed) {
        auto &simd = p_context.builder.simd;

        switch (operation) {
            case ops_and_actions::bitwise_and: return simd.bitwise_and(left, right);
            case ops_and_actions::bitwise_or: return simd.bitwise_or(left, right);
            case ops_and_actions::bitwise_xor: return simd.bitwise_xor(left, right);
            case ops_and_actions::bitwise_left_shift: return simd.shift_left(left, convert_position_count(right, bytecode_type::i32));
            case ops_and_actions::bitwise_right_shift: {
                const auto count = convert_position_count(right, bytecode_type::i32);
                return is_signed ? simd.shift_right_signed(left, count) : simd.shift_right_unsigned(left, count);
            }
            default: throw compiler_exception("bitwise_emitter: this is not a bitwise operation with two SIMD values.");
        }
    }
} // shade
