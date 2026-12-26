//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "place_emitter.hpp"

#include <format>
#include <utility>

#include "../ast/ast_node.hpp"
#include "../compiler_exception.hpp"
#include "../meta/function_definition.hpp"
#include "../meta/type_checker.hpp"
#include "../meta/type_expression.hpp"
#include "creation/first_value_emitter.hpp"
#include "function_context.hpp"
#include "lifetimes/release_rules.hpp"
#include "places/element_emitter.hpp"
#include "places/field_emitter.hpp"
#include "places/variable_emitter.hpp"
#include "reference_emitter.hpp"
#include "texts/text_emitter.hpp"
#include "type_translator.hpp"

namespace shade {
    place_emitter::place_emitter(function_context &context) : p_context(context) {
    }

    register_number place_emitter::emit_target(const ast_node &node) {
        const auto &type = *node.related_type_expression;
        const auto address = reference_emitter(p_context).emit_address(node, type_translator::get_address_level(type), type.is_ptr());

        //a method is never called with a null `this`
        if (type.is_ref && node.type != ast_node_types::this_reference) {
            p_context.set_position(*node.token);
            p_context.builder.checks.check_null(address);
        }

        return address;
    }

    bool place_emitter::is_stored(const ast_node &node) {
        return node.type == ast_node_types::variable_reference
               || node.type == ast_node_types::member_access
               || (node.type == ast_node_types::subscript && !type_checker::is_character_of_text(node))
               || node.type == ast_node_types::this_reference;
    }

    bool place_emitter::is_in_variable(const ast_node &node) {
        if (node.type == ast_node_types::member_access || node.type == ast_node_types::subscript) {
            const auto &container = node.get_child_node(0);

            return type_translator::get_address_level(*container.related_type_expression) == 0 && is_in_variable(container);
        }

        //the struct of a field without a prefix can be anywhere
        return node.type == ast_node_types::variable_reference && node.variable.kind != variable_kind::field;
    }

    type_expression place_emitter::get_container_type(const ast_node &node) const {
        if (node.type == ast_node_types::member_access || node.type == ast_node_types::subscript) {
            const auto &container = node.get_child_node(0);
            const auto &type = *container.related_type_expression;

            if (type_translator::get_address_level(type) == 0) {
                return get_container_type(container);
            }

            return node.type == ast_node_types::member_access ? type.get_underlying_type() : *node.related_type_expression;
        }

        //a field without a prefix belongs to `this`
        if (node.type == ast_node_types::variable_reference && node.variable.kind == variable_kind::field) {
            return p_context.function->this_type.get_underlying_type();
        }

        return *node.related_type_expression;
    }

    register_number place_emitter::emit(const ast_node &node) {
        const auto &type = *node.related_type_expression;

        if (type_translator::get_address_level(type) > 0) {
            return emit_target(node);
        }

        if (is_stored(node)) {
            return emit_storage(node);
        }

        if (type_translator::get_storage(type) == storage_kind::in_memory && (node.type == ast_node_types::function_call || node.type == ast_node_types::conditional_expression)) {
            return p_context.expressions.emit_register(node);
        }

        first_value_emitter values(p_context);

        const bool is_constant_text = type_translator::is_text(type) && text_emitter::is_constant(node);

        if (release_rules::needs_release(type) && !is_constant_text) {
            return p_context.scopes.emit_temporary(node, type, [&](const register_number address) { values.emit(node, type, address); });
        }

        const auto address = p_context.scopes.add_temporary(node, type);
        values.emit(node, type, address);

        return address;
    }

    register_number place_emitter::emit_storage(const ast_node &node) {
        switch (node.type) {
            case ast_node_types::variable_reference: return variable_emitter(p_context).emit(node);
            case ast_node_types::member_access: return field_emitter(p_context).emit(node);
            case ast_node_types::subscript: return element_emitter(p_context).emit(node);
            default: throw compiler_exception(std::format("place_emitter: a place of kind {} is not supported yet.", std::to_underlying(node.type)));
        }
    }
} // shade
