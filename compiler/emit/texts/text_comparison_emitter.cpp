//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "text_comparison_emitter.hpp"

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/runtime_function.hpp>

#include "../../ast/ast_node.hpp"
#include "../../lang/ops_and_actions.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_expression.hpp"
#include "../expressions/comparison_emitter.hpp"
#include "../function_context.hpp"
#include "../type_translator.hpp"
#include "emitted_text.hpp"
#include "text_emitter.hpp"

namespace shade {
    text_comparison_emitter::text_comparison_emitter(function_context &context) : p_context(context) {
    }

    bool text_comparison_emitter::compares_texts(const ast_node &node) {
        const auto is_text = [](const ast_node &operand) {
            //only a string can have the value null
            return type_checker::is_null(operand) || type_translator::is_text(operand.related_type_expression->get_underlying_type());
        };

        return is_text(node.get_child_node(0)) || is_text(node.get_child_node(1));
    }

    register_number text_comparison_emitter::compare_with_null(const ast_node &node, const ast_node &text) {
        const auto address = text_emitter(p_context).emit_operand(text, false).address;

        return comparison_emitter(p_context).compare_integers(get_operation_from_spelling(node.value), address, p_context.builder.constants.address(0), false);
    }

    register_number text_comparison_emitter::emit(const ast_node &node) {
        auto &builder = p_context.builder;
        const auto &left_node = node.get_child_node(0);
        const auto &right_node = node.get_child_node(1);

        if (left_node.type == ast_node_types::null_value || right_node.type == ast_node_types::null_value) {
            return compare_with_null(node, left_node.type == ast_node_types::null_value ? right_node : left_node);
        }

        const auto left = text_emitter(p_context).emit_operand(left_node, text_emitter::can_replace_text(right_node));
        const auto right = text_emitter(p_context).emit_operand(right_node, false);
        const auto operation = get_operation_from_spelling(node.value);
        p_context.set_position(*node.token);

        if (operation == ops_and_actions::compare_equal || operation == ops_and_actions::compare_not_equal) {
            const auto are_equal = builder.calls.call_runtime(runtime_function::equal_texts, {left.address, left.length, right.address, right.length}).front();

            return operation == ops_and_actions::compare_equal ? are_equal : builder.comparisons.logical_not(are_equal);
        }

        for (const auto &operand : {left, right}) {
            if (operand.can_be_null) {
                builder.checks.check_null(operand.address);
            }
        }

        const auto order = builder.calls.call_runtime(runtime_function::compare_texts, {left.address, left.length, right.address, right.length}).front();

        return comparison_emitter(p_context).compare_integers(operation, order, builder.constants.integer(bytecode_type::i32, 0), true);
    }
} // shade
