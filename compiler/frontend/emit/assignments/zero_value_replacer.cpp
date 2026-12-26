//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "zero_value_replacer.hpp"

#include <ranges>

#include "../../meta/type_definition.hpp"
#include "../../meta/type_expression.hpp"
#include "../../meta/variable_definition.hpp"
#include "../creation/element_loop.hpp"
#include "../creation/field_value_emitter.hpp"
#include "../creation/first_value_emitter.hpp"
#include "../creation/zero_value_emitter.hpp"
#include "../function_context.hpp"
#include "../lifetimes/release_emitter.hpp"
#include "../lifetimes/release_rules.hpp"
#include "value_replacer.hpp"

namespace shade {
    zero_value_replacer::zero_value_replacer(function_context &context, const source_position &position) : p_context(context), p_position(position), p_temporaries(context, position) {
    }

    void zero_value_replacer::replace_array(const type_expression &type, const register_number address) {
        const auto element_type = type.get_element_type();

        //only the releases can be seen, and these are always done from the last element to the first
        element_loop(p_context).emit_reversed(type.array_parts.front().size, [&](const register_number index) {
            p_context.scopes.open_pass();
            replace(element_type, p_context.builder.constants.element_address(address, index, element_type.get_size()));
            p_context.scopes.close();
        });
    }

    void zero_value_replacer::replace_default_value(const variable_definition &field, const register_number address) {
        const auto &type = field.type_declaration;
        const auto temporary = p_temporaries.get_new_value(type);
        first_value_emitter(p_context).emit(*field.variable_expression, type, temporary);
        value_replacer(p_context).store_value(type, address, temporary, p_temporaries, {}, p_position);
    }

    void zero_value_replacer::replace_fields(const type_expression &type, const register_number address) {
        for (const auto &field : type.type->fields | std::views::reverse) {
            if (!release_rules::needs_release(field.type_declaration)) {
                field_value_emitter(p_context).emit(field, address, p_position);
                continue;
            }

            const auto field_address = p_context.builder.constants.offset_address(address, field.offset);

            if (field.variable_expression != nullptr) {
                replace_default_value(field, field_address);
            } else {
                replace(field.type_declaration, field_address);
            }
        }
    }

    void zero_value_replacer::replace_value(const type_expression &type, const register_number address) {
        zero_value_emitter zeros(p_context);
        const auto temporary = p_temporaries.get_new_value(type);

        if (release_rules::runs_destructor(type) && zeros.is_cleared(type)) {
            //nothing has to be calculated, so only the old value needs the temporary place
            first_value_emitter(p_context).copy(type, temporary, address);
            zeros.emit_in_memory(type, address, p_position);
            release_emitter(p_context).emit(type, temporary, p_position);
            return;
        }

        zeros.emit_in_memory(type, temporary, p_position);
        value_replacer(p_context).store_value(type, address, temporary, p_temporaries, {}, p_position);
    }

    void zero_value_replacer::replace(const type_expression &type, const register_number address) {
        if (type.is_owned) {
            value_replacer(p_context).release_object(type, address, p_position);
            return;
        }

        zero_value_emitter zeros(p_context);

        if (!release_rules::needs_release(type)) {
            zeros.emit_in_memory(type, address, p_position);
        } else if (!type.contains_fixed_array()) {
            replace_value(type, address);
        } else if (!release_rules::runs_destructor(type) && zeros.is_cleared(type)) {
            //no other code runs, so nobody can see the order
            release_emitter(p_context).emit(type, address, p_position);
            zeros.emit_in_memory(type, address, p_position);
        } else if (type.is_array()) {
            replace_array(type, address);
        } else {
            replace_fields(type, address);
        }
    }

    void zero_value_replacer::emit(const type_expression &type, const register_number address) {
        replace(type, address);
        p_temporaries.give_back();
    }
} // shade
