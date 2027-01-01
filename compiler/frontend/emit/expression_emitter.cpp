//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "expression_emitter.hpp"

#include <format>
#include <optional>
#include <utility>

#include "../ast/ast_node.hpp"
#include "../compiler_exception.hpp"
#include "../lang/ops_and_actions.hpp"
#include "../meta/type_checker.hpp"
#include "../meta/type_expression.hpp"
#include "calls/function_call_emitter.hpp"
#include "conversions/conversion_emitter.hpp"
#include "creation/zero_value_emitter.hpp"
#include "emitted_function.hpp"
#include "expressions/arithmetic_emitter.hpp"
#include "expressions/bitwise_emitter.hpp"
#include "expressions/comparison_emitter.hpp"
#include "expressions/conditional_expression_emitter.hpp"
#include "expressions/enum_value_emitter.hpp"
#include "expressions/function_value_emitter.hpp"
#include "expressions/increment_emitter.hpp"
#include "expressions/length_emitter.hpp"
#include "expressions/literal_emitter.hpp"
#include "expressions/logical_emitter.hpp"
#include "expressions/moved_value_emitter.hpp"
#include "expressions/reference_comparison_emitter.hpp"
#include "expressions/stored_value_emitter.hpp"
#include "function_context.hpp"
#include "simd/simd_call_emitter.hpp"
#include "simd/simd_element_emitter.hpp"
#include "simd/simd_list_emitter.hpp"
#include "texts/character_emitter.hpp"
#include "texts/emitted_text.hpp"
#include "texts/text_emitter.hpp"
#include "type_translator.hpp"

namespace shade {
    namespace {
        bool is_in_memory(const ast_node &node) {
            return type_translator::get_storage(*node.related_type_expression) == storage_kind::in_memory;
        }
    }

    expression_emitter::expression_emitter(function_context &context) : p_context(context) {
    }

    emitted_value expression_emitter::emit_operation(const ast_node &node) {
        switch (get_operation_from_spelling(node.value)) {
            case ops_and_actions::add:
            case ops_and_actions::subtract:
            case ops_and_actions::multiply:
            case ops_and_actions::divide:
            case ops_and_actions::modulo:
                return {.value = arithmetic_emitter(p_context).emit(node), .size = std::nullopt};
            case ops_and_actions::bitwise_and:
            case ops_and_actions::bitwise_or:
            case ops_and_actions::bitwise_xor:
            case ops_and_actions::bitwise_not:
            case ops_and_actions::bitwise_left_shift:
            case ops_and_actions::bitwise_right_shift:
                return {.value = bitwise_emitter(p_context).emit(node), .size = std::nullopt};
            case ops_and_actions::compare_equal:
            case ops_and_actions::compare_not_equal:
            case ops_and_actions::compare_less:
            case ops_and_actions::compare_less_equal:
            case ops_and_actions::compare_greater:
            case ops_and_actions::compare_greater_equal:
                return {.value = comparison_emitter(p_context).emit(node), .size = std::nullopt};
            case ops_and_actions::compare_reference_equal:
            case ops_and_actions::compare_reference_not_equal:
                return {.value = reference_comparison_emitter(p_context).emit(node), .size = std::nullopt};
            case ops_and_actions::logical_and:
            case ops_and_actions::logical_or:
            case ops_and_actions::logical_not:
                return {.value = logical_emitter(p_context).emit(node), .size = std::nullopt};
            default:
                throw compiler_exception(std::format("expression_emitter: the operator `{}` is not supported yet.", node.value.to_c_string()));
        }
    }

    emitted_value expression_emitter::emit_result(const ast_node &node) {
        if (type_translator::get_address_level(*node.related_type_expression) > 0) {
            return {.value = stored_value_emitter(p_context).emit(node), .size = std::nullopt};
        }

        //a constructor always writes to memory, also for an alias that is in a register afterwards
        if (function_call_emitter::is_constructor_call(node) && !is_in_memory(node)) {
            return {.value = p_context.builder.memory.load(type_translator::get_type(*node.related_type_expression), p_context.places.emit(node)), .size = std::nullopt};
        }

        return node.type == ast_node_types::function_call ? function_call_emitter(p_context).emit(node) : conditional_expression_emitter(p_context).emit(node);
    }

    emitted_value expression_emitter::emit(const ast_node &node) {
        if (const auto known_value = p_context.known_values.find(&node); known_value != p_context.known_values.end()) {
            return {.value = known_value->second, .size = std::nullopt};
        }

        if (node.related_type_expression != nullptr && type_translator::is_text(node.related_type_expression->get_underlying_type())) {
            const auto text = text_emitter(p_context).emit_read(node);

            return {.value = text.address, .size = text.length};
        }

        if (node.related_type_expression != nullptr && node.related_type_expression->is_function()) {
            const auto function = function_value_emitter(p_context).emit(node);

            return {.value = function.address, .size = function.object};
        }

        switch (node.type) {
            case ast_node_types::array_list:
                if (!is_in_memory(node)) {
                    return {.value = simd_list_emitter(p_context).emit(node), .size = std::nullopt};
                }

                return {.value = p_context.places.emit(node), .size = std::nullopt};
            case ast_node_types::initializer_list: return {.value = is_in_memory(node) ? p_context.places.emit(node) : simd_list_emitter(p_context).emit_fields(*node.related_type_expression, &node), .size = std::nullopt};
            case ast_node_types::constant_value:
            case ast_node_types::sizeof_statement: return {.value = literal_emitter(p_context).emit(node), .size = std::nullopt};
            case ast_node_types::conversion: return {.value = conversion_emitter(p_context).emit(node), .size = std::nullopt};
            case ast_node_types::conditional_expression:
            case ast_node_types::function_call: return emit_result(node);
            case ast_node_types::enum_value: return {.value = enum_value_emitter(p_context).emit(node), .size = std::nullopt};
            case ast_node_types::increment: return {.value = increment_emitter(p_context).emit(node), .size = std::nullopt};
            case ast_node_types::move: {
                moved_value_emitter moved_values(p_context);
                const auto &value = node.get_child_node(0);

                return {.value = is_in_memory(node) ? p_context.places.emit(node) : moved_values.emit_registers(value, moved_values.get_moved_type(value)).front(), .size = std::nullopt};
            }
            case ast_node_types::operation: return emit_operation(node);
            case ast_node_types::length_of_statement: return {.value = length_emitter(p_context).emit(node), .size = std::nullopt};
            case ast_node_types::byte_length: return {.value = character_emitter(p_context).emit_byte_length(node), .size = std::nullopt};
            case ast_node_types::simd_call: return {.value = simd_call_emitter(p_context).emit(node), .size = std::nullopt};
            case ast_node_types::subscript:
                if (type_checker::is_character_of_text(node)) {
                    return {.value = character_emitter(p_context).emit(node), .size = std::nullopt};
                }

                if (type_checker::is_simd_element(node)) {
                    return {.value = simd_element_emitter(p_context).emit(node), .size = std::nullopt};
                }

                return {.value = stored_value_emitter(p_context).emit(node), .size = std::nullopt};
            case ast_node_types::member_access:
            case ast_node_types::this_reference:
            case ast_node_types::variable_reference: return {.value = stored_value_emitter(p_context).emit(node), .size = std::nullopt};
            case ast_node_types::zero_value: return {.value = is_in_memory(node) ? p_context.places.emit(node) : zero_value_emitter(p_context).emit(*node.related_type_expression, function_context::get_position(*node.token)), .size = std::nullopt};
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
