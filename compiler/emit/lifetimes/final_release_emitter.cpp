//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "final_release_emitter.hpp"

#include <ranges>
#include <variant>

#include "../../meta/source_position.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/type_expression.hpp"
#include "../../meta/variable_definition.hpp"
#include "../assignments/value_replacer.hpp"
#include "../creation/element_loop.hpp"
#include "../creation/field_value_emitter.hpp"
#include "../function_context.hpp"
#include "release_emitter.hpp"
#include "release_rules.hpp"
#include "released_value.hpp"

namespace shade {
    final_release_emitter::final_release_emitter(function_context &context) : p_context(context) {
    }

    void final_release_emitter::release_owners(const type_expression &type, const register_number address, const source_position &position, const bool is_zero_afterwards) {
        auto &builder = p_context.builder;

        if (type.is_owned) {
            value_replacer(p_context).release_object(type, address, position);
            return;
        }

        if (type.is_array()) {
            const auto element_type = type.get_element_type();

            element_loop(p_context).emit_reversed(type.array_parts.front().size, [&](const register_number index) {
                release_owners(element_type, builder.constants.element_address(address, index, element_type.get_size()), position, is_zero_afterwards);
            });

            return;
        }

        for (const auto &field : type.type->fields | std::views::reverse) {
            if (release_rules::needs_release(field.type_declaration)) {
                release_owners(field.type_declaration, builder.constants.offset_address(address, field.offset), position, is_zero_afterwards);
            }
        }

        if (!is_zero_afterwards) {
            return;
        }

        //an owner stays null, because nothing would release the object of a default value
        for (const auto &field : type.type->fields) {
            if (!release_rules::needs_release(field.type_declaration)) {
                field_value_emitter(p_context).emit(field, address, position);
            }
        }
    }

    void final_release_emitter::emit(const released_value &value, const register_number address) {
        const auto &place = std::get<released_place>(value.place);

        if (place.state) {
            p_context.flags.set(*place.state, false);
        }

        if (release_rules::has_destructor(value.type)) {
            release_emitter(p_context).emit(value.type, address, value.position);
        } else {
            release_owners(value.type, address, value.position, place.is_zero_afterwards);
        }
    }
} // shade
