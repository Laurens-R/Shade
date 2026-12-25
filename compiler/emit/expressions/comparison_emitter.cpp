//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "comparison_emitter.hpp"

#include <shared/bytecode/bytecode_type.hpp>

#include "../../ast/ast_node.hpp"
#include "../../compiler_exception.hpp"
#include "../../meta/type_expression.hpp"
#include "../function_context.hpp"
#include "../texts/text_comparison_emitter.hpp"
#include "../type_translator.hpp"

namespace shade {
    comparison_emitter::comparison_emitter(function_context &context) : p_context(context) {
    }

    register_number comparison_emitter::compare_integers(const ops_and_actions operation, const register_number left, const register_number right, const bool is_signed) {
        auto &comparisons = p_context.builder.comparisons;

        switch (operation) {
            case ops_and_actions::compare_equal: return comparisons.equal(left, right);
            case ops_and_actions::compare_not_equal: return comparisons.not_equal(left, right);
            case ops_and_actions::compare_less: return is_signed ? comparisons.less_signed(left, right) : comparisons.less_unsigned(left, right);
            case ops_and_actions::compare_less_equal: return is_signed ? comparisons.less_equal_signed(left, right) : comparisons.less_equal_unsigned(left, right);
            case ops_and_actions::compare_greater: return is_signed ? comparisons.less_signed(right, left) : comparisons.less_unsigned(right, left);
            case ops_and_actions::compare_greater_equal: return is_signed ? comparisons.less_equal_signed(right, left) : comparisons.less_equal_unsigned(right, left);
            default: throw compiler_exception("comparison_emitter: this is not a comparison of two integers.");
        }
    }

    register_number comparison_emitter::compare_floating_point(const ops_and_actions operation, const register_number left, const register_number right) {
        auto &comparisons = p_context.builder.comparisons;

        switch (operation) {
            case ops_and_actions::compare_equal: return comparisons.float_equal(left, right);
            case ops_and_actions::compare_not_equal: return comparisons.float_not_equal(left, right);
            case ops_and_actions::compare_less: return comparisons.float_less(left, right);
            case ops_and_actions::compare_less_equal: return comparisons.float_less_equal(left, right);
            case ops_and_actions::compare_greater: return comparisons.float_less(right, left);
            case ops_and_actions::compare_greater_equal: return comparisons.float_less_equal(right, left);
            default: throw compiler_exception("comparison_emitter: this is not a comparison of two floating-point numbers.");
        }
    }

    register_number comparison_emitter::emit(const ast_node &node) {
        const auto operation = get_operation_from_spelling(node.value);

        if (text_comparison_emitter::compares_texts(node)) {
            return text_comparison_emitter(p_context).emit(node);
        }

        //the node itself is a `bool`, and both operands have the same type
        const auto operand_type = node.get_child_node(0).related_type_expression->get_underlying_type();
        const auto left = p_context.expressions.emit_register(node.get_child_node(0));
        const auto right = p_context.expressions.emit_register(node.get_child_node(1));
        const auto register_type = type_translator::get_type(operand_type);

        if (is_floating_point(register_type)) {
            return compare_floating_point(operation, left, right);
        }

        const bool is_equality = operation == ops_and_actions::compare_equal || operation == ops_and_actions::compare_not_equal;

        if (register_type == bytecode_type::boolean && !is_equality) {
            auto &conversions = p_context.builder.conversions;
            const auto left_number = conversions.extend_unsigned(left, bytecode_type::i32);
            const auto right_number = conversions.extend_unsigned(right, bytecode_type::i32);

            return compare_integers(operation, left_number, right_number, true);
        }

        return compare_integers(operation, left, right, type_translator::is_signed(operand_type));
    }
} // shade
