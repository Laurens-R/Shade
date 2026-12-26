//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "final_release_emitter.hpp"

#include <algorithm>
#include <cstddef>
#include <ranges>
#include <variant>

#include "../../ast/ast_node.hpp"
#include "../../meta/source_position.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/type_expression.hpp"
#include "../../meta/variable_definition.hpp"
#include "../assignments/value_replacer.hpp"
#include "../creation/element_loop.hpp"
#include "../creation/field_value_emitter.hpp"
#include "../function_context.hpp"
#include "../texts/text_emitter.hpp"
#include "../type_translator.hpp"
#include "release_emitter.hpp"
#include "release_rules.hpp"
#include "released_value.hpp"

namespace shade {
    final_release_emitter::final_release_emitter(function_context &context) : p_context(context) {
    }

    bool final_release_emitter::has_known_zero_value(const type_expression &type) {
        if (!release_rules::needs_release(type) || type.is_owned || type_translator::is_text(type)) {
            return true;
        }

        if (type.is_array()) {
            return has_known_zero_value(type.get_element_type());
        }

        return std::ranges::all_of(type.type->fields, [](const variable_definition &field) { return has_known_zero_value(field); });
    }

    bool final_release_emitter::has_known_zero_value(const variable_definition &field) {
        return field.variable_expression != nullptr ? is_known(*field.variable_expression, field.type_declaration) : has_known_zero_value(field.type_declaration);
    }

    bool final_release_emitter::is_known(const ast_node &value, const type_expression &type) {
        if (!release_rules::needs_release(type) || value.type == ast_node_types::null_value) {
            return true;
        }

        if (type_translator::is_text(type)) {
            return text_emitter::is_constant(value);
        }

        if (value.type == ast_node_types::array_list && !type.is_owned) {
            const auto element_type = type.get_element_type();

            return std::ranges::all_of(std::views::iota(size_t{0}, value.get_argument_node_count()), [&](const size_t index) { return is_known(value.get_argument_node(index), element_type); });
        }

        if (value.type != ast_node_types::initializer_list) {
            return false;
        }

        return std::ranges::all_of(type.type->fields, [&value](const variable_definition &field) {
            for (size_t index = 0; index < value.get_argument_node_count(); ++index) {
                if (const auto &assignment = value.get_argument_node(index); assignment.get_child_node(0).value == field.name) {
                    return is_known(assignment.get_child_node(1), field.type_declaration);
                }
            }

            return has_known_zero_value(field);
        });
    }

    void final_release_emitter::release_owners(const type_expression &type, const register_number address, const source_position &position, const bool is_zero_afterwards) {
        auto &builder = p_context.builder;

        if (type.is_owned) {
            value_replacer(p_context).release_object(type, address, position);
            return;
        }

        if (type_translator::is_text(type)) {
            const auto text = builder.memory.load(bytecode_type::address, address);
            builder.memory.store(address, builder.constants.address(0));
            release_emitter(p_context).emit_text(text, position);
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

        //an owner stays null, because nothing would release the object of a default value. That is not needed for a text that is known.
        for (const auto &field : type.type->fields) {
            const bool has_default_value = field.variable_expression != nullptr && field.variable_expression->type != ast_node_types::null_value;

            if (!release_rules::needs_release(field.type_declaration) || (has_default_value && has_known_zero_value(field))) {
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
