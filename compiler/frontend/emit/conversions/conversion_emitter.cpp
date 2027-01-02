//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "conversion_emitter.hpp"

#include <format>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/simd_shape.hpp>
#include <shared/spelling.hpp>

#include "../../ast/ast_node.hpp"
#include "../../compiler_exception.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/type_expression.hpp"
#include "../function_context.hpp"
#include "../simd/simd_list_emitter.hpp"
#include "../type_translator.hpp"
#include "boolean_conversion_emitter.hpp"
#include "character_conversion_emitter.hpp"
#include "enum_conversion_emitter.hpp"
#include "number_conversion_emitter.hpp"
#include "reference_conversion_emitter.hpp"

namespace shade {
    conversion_emitter::conversion_emitter(function_context &context) : p_context(context) {
    }

    register_number conversion_emitter::emit(const ast_node &node) {
        const auto &operand = node.get_child_node(0);
        const auto &from = *operand.related_type_expression;
        const auto &to = *node.related_type_expression;

        //only an alias of an array and its original type can be converted without a register
        if (type_translator::get_storage(to) == storage_kind::in_memory) {
            return p_context.places.emit(node);
        }

        if (reference_conversion_emitter::uses_address(from, to)) {
            return reference_conversion_emitter(p_context).emit(operand);
        }

        if (const auto constant = character_conversion_emitter::find_constant(node)) {
            return p_context.builder.constants.integer(type_translator::get_value_type(to), *constant);
        }

        if (const auto to_type = type_translator::get_value_type(to); is_simd(to_type)) {
            if (const auto repeated_constant = simd_list_emitter(p_context).emit_repeated_constant(operand, to_type)) {
                return *repeated_constant;
            }
        }

        const auto value = p_context.expressions.emit_register(operand);

        if (enum_conversion_emitter::needs_check(from, to)) {
            const auto number = convert(value, from, to);
            enum_conversion_emitter(p_context).check(number, *to.type, *node.token);

            return number;
        }

        return convert(value, from, to);
    }

    register_number conversion_emitter::convert_elements(const register_number value, const type_expression &from, const type_expression &to) {
        auto &simd = p_context.builder.simd;

        if (is_floating_point(get_simd_shape(type_translator::get_value_type(to)).element)) {
            return type_translator::is_signed(from) ? simd.signed_to_float(value) : simd.unsigned_to_float(value);
        }

        return type_translator::is_signed(to) ? simd.float_to_signed(value) : simd.float_to_unsigned(value);
    }

    register_number conversion_emitter::convert(const register_number value, const type_expression &from, const type_expression &to) {
        if (character_conversion_emitter::makes_character(from, to)) {
            return character_conversion_emitter(p_context).convert(value, from, to);
        }

        if (type_translator::is_text(from.get_underlying_type())) {
            if (type_translator::get_value_type(to) != bytecode_type::boolean) {
                throw compiler_exception(std::format("conversion_emitter: a `{}` can only be converted to a `{}`.", spelling::types::keyword_string, spelling::types::boolean));
            }

            return p_context.builder.comparisons.not_equal(value, p_context.builder.constants.address(0));
        }

        const auto from_type = type_translator::get_value_type(from);
        const auto to_type = type_translator::get_value_type(to);

        if (from_type == to_type) {
            return value;
        }

        if (is_simd(to_type)) {
            return is_simd(from_type) ? convert_elements(value, from, to) : p_context.builder.simd.splat(to_type, convert(value, from, type_checker::get_literal_type(to.get_underlying_type())));
        }

        if (from_type == bytecode_type::boolean || to_type == bytecode_type::boolean) {
            return boolean_conversion_emitter(p_context).convert(value, from, to);
        }

        return number_conversion_emitter(p_context).convert(value, from, to);
    }
} // shade
