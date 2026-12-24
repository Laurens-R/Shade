//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "move_assignment_emitter.hpp"

#include "../../ast/ast_node.hpp"
#include "../../ast/variable_identity.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/source_position.hpp"
#include "../../meta/type_expression.hpp"
#include "../creation/first_value_emitter.hpp"
#include "../expressions/moved_value_emitter.hpp"
#include "../function_context.hpp"
#include "../lifetimes/release_rules.hpp"
#include "../place_emitter.hpp"
#include "../temporary_places.hpp"
#include "../type_translator.hpp"
#include "moved_array_replacer.hpp"
#include "value_replacer.hpp"

namespace shade {
    move_assignment_emitter::move_assignment_emitter(function_context &context) : p_context(context) {
    }

    void move_assignment_emitter::emit(const ast_node &node) {
        const auto &target = node.get_child_node(0);
        const auto &value = node.get_child_node(1);
        const auto &type = *target.related_type_expression;

        if (release_rules::needs_release(type)) {
            value_replacer(p_context).emit(node);
            return;
        }

        const source_position position = function_context::get_position(*node.token);
        const auto address = p_context.places.emit_storage(target);
        first_value_emitter values(p_context);
        moved_value_emitter moved_values(p_context);

        if (type_translator::get_storage(type) != storage_kind::in_memory) {
            values.store(address, moved_values.emit_registers(value, type));
            return;
        }

        if (type.contains_fixed_array()) {
            moved_array_replacer(p_context, {}, position, place_emitter::is_in_variable(target)).emit(value, type, address, true);
            return;
        }

        //a new value can still use the target, and the target can be the variable that is moved
        temporary_places temporaries(p_context, position);
        const auto temporary = temporaries.get_new_value(type);
        moved_values.emit(value, type, temporary);
        values.copy(type, address, temporary);
        temporaries.give_back();
    }
} // shade
