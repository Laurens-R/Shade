//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "arithmetic_emitter.hpp"

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/simd_shape.hpp>

#include "../../ast/ast_node.hpp"
#include "../../compiler_exception.hpp"
#include "../function_context.hpp"
#include "../type_translator.hpp"

namespace shade {
    arithmetic_emitter::arithmetic_emitter(function_context &context) : p_context(context) {
    }

    register_number arithmetic_emitter::negate(const ast_node &node) {
        const auto value = p_context.expressions.emit_register(node.get_child_node(1));
        auto &builder = p_context.builder;
        const auto type = type_translator::get_value_type(*node.related_type_expression);

        if (is_simd(type)) {
            return is_floating_point(get_simd_shape(type).element) ? builder.simd.float_negate(value) : builder.simd.negate(value);
        }

        return is_floating_point(type) ? builder.floats.negate(value) : builder.integers.negate(value);
    }

    register_number arithmetic_emitter::calculate_integers(const ops_and_actions operation, const register_number left, const register_number right, const bool is_signed) {
        auto &integers = p_context.builder.integers;

        switch (operation) {
            case ops_and_actions::add: return integers.add(left, right);
            case ops_and_actions::subtract: return integers.subtract(left, right);
            case ops_and_actions::multiply: return integers.multiply(left, right);
            case ops_and_actions::divide: return is_signed ? integers.divide_signed(left, right) : integers.divide_unsigned(left, right);
            case ops_and_actions::modulo: return is_signed ? integers.remainder_signed(left, right) : integers.remainder_unsigned(left, right);
            default: throw compiler_exception("arithmetic_emitter: this is not an arithmetic operation with integers.");
        }
    }

    register_number arithmetic_emitter::calculate_floating_point(const ops_and_actions operation, const register_number left, const register_number right) {
        auto &floats = p_context.builder.floats;

        switch (operation) {
            case ops_and_actions::add: return floats.add(left, right);
            case ops_and_actions::subtract: return floats.subtract(left, right);
            case ops_and_actions::multiply: return floats.multiply(left, right);
            case ops_and_actions::divide: return floats.divide(left, right);
            case ops_and_actions::modulo: return floats.remainder(left, right);
            default: throw compiler_exception("arithmetic_emitter: this is not an arithmetic operation with floating-point numbers.");
        }
    }

    register_number arithmetic_emitter::calculate_simd(const ops_and_actions operation, const register_number left, const register_number right, const bool has_floating_point) {
        auto &simd = p_context.builder.simd;

        switch (operation) {
            case ops_and_actions::add: return has_floating_point ? simd.float_add(left, right) : simd.add(left, right);
            case ops_and_actions::subtract: return has_floating_point ? simd.float_subtract(left, right) : simd.subtract(left, right);
            case ops_and_actions::multiply: return has_floating_point ? simd.float_multiply(left, right) : simd.multiply(left, right);
            case ops_and_actions::divide: return simd.float_divide(left, right);
            default: throw compiler_exception("arithmetic_emitter: this is not an arithmetic operation with SIMD values.");
        }
    }

    register_number arithmetic_emitter::emit(const ast_node &node) {
        if (node.is_unary_operation) {
            return negate(node);
        }

        const auto left = p_context.expressions.emit_register(node.get_child_node(0));
        const auto right = p_context.expressions.emit_register(node.get_child_node(1));

        return calculate(get_operation_from_spelling(node.value), left, right, *node.related_type_expression, *node.token);
    }

    register_number arithmetic_emitter::calculate(const ops_and_actions operation, const register_number left, const register_number right, const type_expression &type, const language_token &token) {
        const auto register_type = type_translator::get_value_type(type);

        if (is_simd(register_type)) {
            return calculate_simd(operation, left, right, is_floating_point(get_simd_shape(register_type).element));
        }

        if (is_floating_point(register_type)) {
            return calculate_floating_point(operation, left, right);
        }

        if (operation == ops_and_actions::divide || operation == ops_and_actions::modulo) {
            p_context.set_position(token);
            p_context.builder.checks.check_divisor(right);
        }

        return calculate_integers(operation, left, right, type_translator::is_signed(type));
    }
} // shade
