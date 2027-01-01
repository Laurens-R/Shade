//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "value_assignment_emitter.hpp"

#include "../../ast/ast_node.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/source_position.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_expression.hpp"
#include "../creation/first_value_emitter.hpp"
#include "../function_context.hpp"
#include "../lifetimes/release_rules.hpp"
#include "../simd/array_calculation_emitter.hpp"
#include "../temporary_places.hpp"
#include "../type_translator.hpp"
#include "array_copy_emitter.hpp"
#include "value_replacer.hpp"

namespace shade {
    value_assignment_emitter::value_assignment_emitter(function_context &context) : p_context(context) {
    }

    bool value_assignment_emitter::has_new_value(const ast_node &value) {
        if (type_translator::get_address_level(*value.related_type_expression) > 0) {
            return false;
        }

        if (value.type == ast_node_types::conditional_expression) {
            return has_new_value(value.get_argument_node(1)) || has_new_value(value.get_argument_node(2));
        }

        return !place_emitter::is_stored(value);
    }

    void value_assignment_emitter::copy_value(const ast_node &value, const type_expression &type, const register_number address, const source_position &position) {
        first_value_emitter values(p_context);

        //a new value goes to a temporary place first, because it can still use the target
        if (!temporary_places::is_large(type) || !has_new_value(value)) {
            values.copy(type, address, p_context.places.emit(value));
            return;
        }

        temporary_places temporaries(p_context, position);
        const auto temporary = temporaries.get_new_value(type);
        values.emit(value, type, temporary);
        values.copy(type, address, temporary);
        temporaries.give_back();
    }

    void value_assignment_emitter::emit(const ast_node &node) {
        const auto &target = node.get_child_node(0);
        const auto &value = node.get_child_node(1);
        const auto type = target.related_type_expression->get_underlying_type();

        if (type_checker::is_array_calculation(value)) {
            array_calculation_emitter(p_context).emit(node);
            return;
        }

        if (release_rules::needs_release(type)) {
            value_replacer(p_context).emit(node);
            return;
        }

        const bool has_array_value = value.type != ast_node_types::null_value && value.related_type_expression->is_dynamic_array();

        if (type.is_dynamic_array() || (type.is_array() && has_array_value)) {
            array_copy_emitter(p_context).emit(node);
            return;
        }

        const auto address = p_context.places.emit(target);

        if (type_translator::get_storage(type) == storage_kind::in_memory) {
            copy_value(value, type, address, function_context::get_position(*node.token));
        } else {
            p_context.builder.memory.store(address, p_context.expressions.emit_register(value));
        }
    }
} // shade
