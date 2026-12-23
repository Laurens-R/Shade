//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "expression_emitter.hpp"

#include <format>
#include <utility>

#include "../ast/ast_node.hpp"
#include "../compiler_exception.hpp"
#include "../lang/ops_and_actions.hpp"
#include "calls/function_call_emitter.hpp"
#include "conversions/conversion_emitter.hpp"
#include "creation/zero_value_emitter.hpp"
#include "expressions/arithmetic_emitter.hpp"
#include "expressions/bitwise_emitter.hpp"
#include "expressions/comparison_emitter.hpp"
#include "expressions/conditional_expression_emitter.hpp"
#include "expressions/increment_emitter.hpp"
#include "expressions/literal_emitter.hpp"
#include "expressions/logical_emitter.hpp"
#include "expressions/variable_value_emitter.hpp"
#include "function_context.hpp"

namespace shade {
    expression_emitter::expression_emitter(function_context &context) : p_context(context) {
    }

    emitted_value expression_emitter::emit_operation(const ast_node &node) {
        switch (get_operation_from_spelling(node.value)) {
            case ops_and_actions::add:
            case ops_and_actions::subtract:
            case ops_and_actions::multiply:
            case ops_and_actions::divide:
            case ops_and_actions::modulo:
                return {.value = arithmetic_emitter(p_context).emit(node)};
            case ops_and_actions::bitwise_and:
            case ops_and_actions::bitwise_or:
            case ops_and_actions::bitwise_xor:
            case ops_and_actions::bitwise_not:
            case ops_and_actions::bitwise_left_shift:
            case ops_and_actions::bitwise_right_shift:
                return {.value = bitwise_emitter(p_context).emit(node)};
            case ops_and_actions::compare_equal:
            case ops_and_actions::compare_not_equal:
            case ops_and_actions::compare_less:
            case ops_and_actions::compare_less_equal:
            case ops_and_actions::compare_greater:
            case ops_and_actions::compare_greater_equal:
                return {.value = comparison_emitter(p_context).emit(node)};
            case ops_and_actions::logical_and:
            case ops_and_actions::logical_or:
            case ops_and_actions::logical_not:
                return {.value = logical_emitter(p_context).emit(node)};
            default:
                throw compiler_exception(std::format("expression_emitter: the operator `{}` is not supported yet.", node.value.to_c_string()));
        }
    }

    emitted_value expression_emitter::emit(const ast_node &node) {
        switch (node.type) {
            case ast_node_types::constant_value:
            case ast_node_types::sizeof_statement: return {.value = literal_emitter(p_context).emit(node)};
            case ast_node_types::conditional_expression: return conditional_expression_emitter(p_context).emit(node);
            case ast_node_types::conversion: return {.value = conversion_emitter(p_context).emit(node)};
            case ast_node_types::function_call: return function_call_emitter(p_context).emit(node);
            case ast_node_types::increment: return {.value = increment_emitter(p_context).emit(node)};
            case ast_node_types::operation: return emit_operation(node);
            case ast_node_types::variable_reference: return {.value = variable_value_emitter(p_context).emit(node)};
            case ast_node_types::zero_value: return {.value = zero_value_emitter(p_context).emit(*node.related_type_expression)};
            default: throw compiler_exception(std::format("expression_emitter: an expression of kind {} is not supported yet.", std::to_underlying(node.type)));
        }
    }

    register_number expression_emitter::emit_register(const ast_node &node) {
        const auto result = emit(node);

        if (!result.value) {
            throw compiler_exception("expression_emitter: the expression has no value.");
        }

        return *result.value;
    }
} // shade
