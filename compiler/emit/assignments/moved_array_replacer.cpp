//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "moved_array_replacer.hpp"

#include <ranges>

#include "../../ast/ast_node.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/type_expression.hpp"
#include "../../meta/variable_definition.hpp"
#include "../creation/element_loop.hpp"
#include "../creation/first_value_emitter.hpp"
#include "../creation/zero_value_emitter.hpp"
#include "../expressions/conditional_expression_emitter.hpp"
#include "../expressions/moved_value_emitter.hpp"
#include "../function_context.hpp"
#include "../lifetimes/release_emitter.hpp"
#include "../lifetimes/release_rules.hpp"
#include "../place_emitter.hpp"
#include "../type_translator.hpp"
#include "value_replacer.hpp"

namespace shade {
    moved_array_replacer::moved_array_replacer(function_context &context, const variable_identity &variable, const source_position &position, const bool is_target_in_variable) : p_context(context), p_variable(variable), p_position(position), p_is_target_in_variable(is_target_in_variable), p_temporaries(context, position) {
    }

    bool moved_array_replacer::can_lose_value(const ast_node &value, const type_expression &type) const {
        const bool is_in_variable = place_emitter::is_in_variable(value);

        if (release_rules::runs_destructor(type)) {
            return !is_in_variable || !p_is_target_in_variable;
        }

        //without a destructor, the old value must own the object itself
        return !is_in_variable && release_rules::can_own(type, type);
    }

    bool moved_array_replacer::is_moved_at_once(const type_expression &type, const moved_source &source, const moved_part &part) const {
        if (release_rules::runs_destructor(type)) {
            return false;
        }

        if (!source.leaves_zero_value) {
            return true;
        }

        if (!release_rules::needs_release(type)) {
            return !p_context.zeros.needs_constructor(type);
        }

        return part.default_value == nullptr && zero_value_emitter(p_context).is_cleared(type);
    }

    bool moved_array_replacer::is_indivisible(const type_expression &type, const moved_source &source, const moved_part &part) {
        if (source.leaves_zero_value && part.default_value != nullptr) {
            return true;
        }

        if (type.is_array()) {
            return false;
        }

        return type.type->find_destructor() != nullptr || (source.leaves_zero_value && !type.type->find_constructors().empty());
    }

    void moved_array_replacer::leave_behind(const type_expression &type, const moved_source &source, const moved_part &part) {
        if (!source.leaves_zero_value) {
            return;
        }

        if (part.default_value != nullptr) {
            first_value_emitter(p_context).emit(*part.default_value, type, part.source);
        } else {
            zero_value_emitter(p_context).emit_in_memory(type, part.source, source.position);
        }
    }

    void moved_array_replacer::store(const type_expression &type, const register_number target, const register_number new_value, const bool has_old_value) {
        if (has_old_value && release_rules::needs_release(type)) {
            value_replacer(p_context).store_value(type, target, new_value, p_temporaries, p_variable, p_position);
        } else {
            first_value_emitter(p_context).copy(type, target, new_value);
        }
    }

    void moved_array_replacer::move_at_once(const type_expression &type, const moved_source &source, const moved_part &part) {
        const auto move = [&] {
            if (release_rules::needs_release(type)) {
                p_context.flags.emit_if_set(p_variable, [&] { release_emitter(p_context).emit(type, part.target, p_position); });
            }

            first_value_emitter(p_context).copy(type, part.target, part.source);
            leave_behind(type, source, part);
        };

        if (!source.leaves_zero_value) {
            move();
            return;
        }

        //a value that is moved to itself does not change, and must not get its zero value
        auto &builder = p_context.builder;
        const auto is_other_place = builder.comparisons.not_equal(part.target, part.source);
        const auto code = builder.add_block();
        const auto end = builder.add_block();
        builder.block_ends.branch(is_other_place, {.block = code, .arguments = {}}, {.block = end, .arguments = {}});

        builder.set_block(code);
        move();
        builder.block_ends.jump(end);
        builder.set_block(end);
    }

    void moved_array_replacer::move_through_temporary(const type_expression &type, const moved_source &source, const moved_part &part) {
        const auto temporary = p_temporaries.get_new_value(type);
        first_value_emitter(p_context).copy(type, temporary, part.source);
        leave_behind(type, source, part);
        store(type, part.target, temporary, true);
    }

    void moved_array_replacer::move_elements(const type_expression &type, const moved_source &source, const moved_part &part) {
        const auto element_type = type.get_element_type();
        const auto element_size = element_type.get_size();

        element_loop(p_context).emit_reversed(type.array_parts.front().size, [&](const register_number index) {
            auto &constants = p_context.builder.constants;
            const auto target_element = constants.element_address(part.target, index, element_size);
            const auto source_element = constants.element_address(part.source, index, element_size);
            p_context.scopes.open_pass();
            move_part(element_type, source, {.target = target_element, .source = source_element});
            p_context.scopes.close();
        });
    }

    void moved_array_replacer::move_fields(const type_expression &type, const moved_source &source, const moved_part &part) {
        for (const auto &field : type.type->fields | std::views::reverse) {
            auto &constants = p_context.builder.constants;
            const auto target_field = constants.offset_address(part.target, field.offset);
            const auto source_field = constants.offset_address(part.source, field.offset);
            move_part(field.type_declaration, source, {.target = target_field, .source = source_field, .default_value = field.variable_expression.get()});
        }
    }

    void moved_array_replacer::move_part(const type_expression &type, const moved_source &source, const moved_part &part) {
        if (!type.contains_fixed_array()) {
            move_through_temporary(type, source, part);
        } else if (is_moved_at_once(type, source, part)) {
            move_at_once(type, source, part);
        } else if (is_indivisible(type, source, part)) {
            move_through_temporary(type, source, part);
        } else if (type.is_array()) {
            move_elements(type, source, part);
        } else {
            move_fields(type, source, part);
        }
    }

    void moved_array_replacer::move_value(const ast_node &value, const type_expression &type, const register_number address, const bool has_old_value) {
        if (value.type == ast_node_types::conditional_expression) {
            conditional_expression_emitter(p_context).emit_branches(value, [&](const ast_node &branch) { move_value(branch, type, address, has_old_value); });
            return;
        }

        moved_value_emitter moved_values(p_context);
        const bool has_place = moved_value_emitter::is_moved_from_place(value);

        if (has_place && !has_old_value) {
            moved_values.emit(value, type, address);
            return;
        }

        if (!has_place || can_lose_value(value, type)) {
            const auto temporary = p_temporaries.get_new_value(type);
            moved_values.emit(value, type, temporary);
            store(type, address, temporary, has_old_value);
            return;
        }

        const auto source_address = moved_values.emit_source(value, type);
        const moved_source source = {.position = function_context::get_position(*value.token), .leaves_zero_value = moved_values.leaves_zero_value(value)};

        if (!source.leaves_zero_value) {
            moved_values.leave_behind(value, source_address);
        }

        move_part(type, source, {.target = address, .source = source_address});
    }

    void moved_array_replacer::emit(const ast_node &value, const type_expression &type, const register_number address, const bool has_old_value) {
        move_value(value, type, address, has_old_value);
        p_temporaries.give_back();
    }
} // shade
