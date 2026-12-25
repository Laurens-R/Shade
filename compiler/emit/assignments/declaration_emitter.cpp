//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "declaration_emitter.hpp"

#include "../../ast/ast_node.hpp"
#include "../../ast/variable_identity.hpp"
#include "../../lang/spelling.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/source_position.hpp"
#include "../../meta/variable_definition.hpp"
#include "../creation/first_value_emitter.hpp"
#include "../creation/zero_value_emitter.hpp"
#include "../expressions/moved_value_emitter.hpp"
#include "../function_context.hpp"
#include "../lifetimes/release_rules.hpp"
#include "../module_variable_states.hpp"
#include "../places/variable_emitter.hpp"
#include "../storage_place.hpp"
#include "../temporary_places.hpp"
#include "../texts/text_emitter.hpp"
#include "../type_translator.hpp"
#include "moved_array_replacer.hpp"
#include "value_assignment_emitter.hpp"
#include "value_replacer.hpp"

namespace shade {
    declaration_emitter::declaration_emitter(function_context &context) : p_context(context) {
    }

    bool declaration_emitter::is_visible(const variable_definition *const module_variable) const {
        return module_variable != nullptr && p_context.zeros.exists_before_declaration(module_variable->type_declaration);
    }

    void declaration_emitter::emit_value(const ast_node &assignment, const type_expression &type, const register_number address, const bool has_old_value) {
        const auto &value = assignment.get_child_node(1);
        const bool is_moved = assignment.value == spelling::variables::move_assignment;
        const bool needs_temporary = has_old_value && type_translator::get_storage(type) == storage_kind::in_memory;
        const source_position position = function_context::get_position(*assignment.token);
        first_value_emitter values(p_context);

        if (is_moved && needs_temporary && type.contains_fixed_array()) {
            moved_array_replacer(p_context, {}, position, true).emit(value, type, address, true);
        } else if (is_moved && needs_temporary) {
            temporary_places temporaries(p_context, position);
            const auto temporary = temporaries.get_new_value(type);
            moved_value_emitter(p_context).emit(value, type, temporary);
            values.copy(type, address, temporary);
            temporaries.give_back();
        } else if (is_moved) {
            moved_value_emitter(p_context).emit(value, type, address);
        } else if (needs_temporary && !value.related_type_expression->is_dynamic_array()) {
            value_assignment_emitter(p_context).copy_value(value, type, address, position);
        } else {
            values.emit(value, type, address);
        }
    }

    void declaration_emitter::emit(const ast_node &node) {
        const auto &type = *node.related_type_expression;
        const auto *const module_variable = module_variable_states::find_definition(node.variable);
        //nothing has to count a constant text, because it is never released
        const bool has_constant_text = type.is_const && type_translator::is_text(type) && node.get_child_node_count() > 0 && text_emitter::is_constant(node.get_child_node(0).get_child_node(1));
        const bool needs_release = release_rules::needs_release(type) && !has_constant_text;
        const bool has_old_value = is_visible(module_variable) && p_context.variable_states.is_used(*module_variable);

        type_translator::get_storage(type);

        if (module_variable == nullptr) {
            p_context.add_variable(node.variable, type);
        }

        const auto address = variable_emitter(p_context).emit_declared(node);

        if (needs_release && has_old_value) {
            value_replacer(p_context).emit_declaration(node, address);
        } else if (node.get_child_node_count() > 0) {
            //nothing is released here, so nobody has seen the variable
            emit_value(node.get_child_node(0), type, address, has_old_value);
        } else {
            zero_value_emitter(p_context).emit_in_memory(type, address, function_context::get_position(*node.token));
        }

        if (module_variable != nullptr) {
            if (const auto state = p_context.variable_states.find_state(*module_variable)) {
                p_context.flags.set(storage_place(*state), true);
            }
        }

        if (needs_release) {
            p_context.scopes.add_variable(node.variable, type, function_context::get_position(*node.token));
        }
    }
} // shade
