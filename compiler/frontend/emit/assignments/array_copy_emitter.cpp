//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "array_copy_emitter.hpp"

#include <cstddef>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/runtime_error_kind.hpp>
#include <shared/bytecode/runtime_function.hpp>

#include "../../ast/ast_node.hpp"
#include "../../ast/variable_identity.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/source_position.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_expression.hpp"
#include "../array_reference_emitter.hpp"
#include "../creation/array_list_emitter.hpp"
#include "../creation/element_loop.hpp"
#include "../creation/first_value_emitter.hpp"
#include "../function_context.hpp"
#include "../lifetimes/release_emitter.hpp"
#include "../lifetimes/release_rules.hpp"
#include "../temporary_places.hpp"
#include "../texts/share_function_emitter.hpp"
#include "value_assignment_emitter.hpp"
#include "value_replacer.hpp"

namespace shade {
    array_copy_emitter::array_copy_emitter(function_context &context) : p_context(context) {
    }

    bool array_copy_emitter::is_in_block(const ast_node &value) {
        return value.type != ast_node_types::array_list && value.related_type_expression->is_dynamic_array();
    }

    bool array_copy_emitter::has_new_elements(const ast_node &value) {
        //without an array, nothing else uses its elements. It is a runtime error before anything is copied.
        if (type_checker::is_null(value)) {
            return true;
        }

        if (!is_in_block(value)) {
            return value.type == ast_node_types::array_list || value_assignment_emitter::has_new_value(value);
        }

        switch (value.type) {
            case ast_node_types::array_alloc:
            case ast_node_types::move: return true;
            case ast_node_types::conditional_expression: return has_new_elements(value.get_argument_node(1)) && has_new_elements(value.get_argument_node(2));
            case ast_node_types::function_call: return value.related_type_expression->is_owned;
            default: return false;
        }
    }

    emitted_array array_copy_emitter::emit_source(const ast_node &value, const type_expression &element_type, temporary_places &temporaries) {
        const bool is_list = value.type == ast_node_types::array_list;

        if (!is_list && (is_in_block(value) || !value_assignment_emitter::has_new_value(value))) {
            //the elements can only be moved out of a new array, so nothing else may release them
            return array_reference_emitter(p_context).emit_checked(value, release_rules::needs_release(element_type) && has_new_elements(value));
        }

        auto &builder = p_context.builder;
        const auto &type = *value.related_type_expression;
        const size_t count = is_list ? value.get_argument_node_count() : *type_checker::get_known_element_count(type);
        const auto elements = temporaries.get_new_value(multiply_size(element_type.get_size(), count), element_type.get_alignment());

        if (is_list) {
            array_list_emitter(p_context).emit(value, type, elements);
        } else {
            first_value_emitter(p_context).emit(value, type, elements);
        }

        return {.address = elements, .length = builder.constants.integer(bytecode_type::i64, count)};
    }

    void array_copy_emitter::release_source(const ast_node &value, const type_expression &element_type, const emitted_array &source) {
        if (is_in_block(value) && release_rules::needs_release(element_type) && has_new_elements(value)) {
            p_context.set_position(*value.token);
            p_context.builder.calls.call_runtime(runtime_function::free_block, {source.address});
        }
    }

    void array_copy_emitter::check_lengths(const emitted_array &target, const emitted_array &source, const source_position &position) {
        auto &builder = p_context.builder;
        const auto is_same = builder.comparisons.equal(target.length, source.length);
        p_context.set_position(position);
        builder.checks.check(is_same, runtime_error_kind::different_number_of_elements);
    }

    void array_copy_emitter::copy_elements(const type_expression &element_type, const emitted_array &target, const emitted_array &source) {
        auto &builder = p_context.builder;

        if (const size_t element_size = element_type.get_size(); element_size > 0) {
            builder.memory.copy_memory(target.address, source.address, builder.integers.multiply(target.length, builder.constants.integer(bytecode_type::i64, element_size)));
        }
    }

    void array_copy_emitter::swap_elements(const type_expression &element_type, const emitted_array &target, const emitted_array &source, temporary_places &temporaries) {
        const size_t element_size = element_type.get_size();

        if (element_size == 0) {
            return;
        }

        const auto temporary = temporaries.get_old_value(element_type);

        element_loop(p_context).emit([&target] { return target.length; }, [&](const register_number index) {
            auto &constants = p_context.builder.constants;
            const auto old_element = constants.element_address(target.address, index, element_size);
            const auto new_element = constants.element_address(source.address, index, element_size);
            first_value_emitter values(p_context);
            values.copy(element_type, temporary, old_element);
            values.copy(element_type, old_element, new_element);
            values.copy(element_type, new_element, temporary);
        });
    }

    void array_copy_emitter::replace_elements(const ast_node &value, const type_expression &element_type, const emitted_array &target, const emitted_array &source, temporary_places &temporaries, const variable_identity &variable, const source_position &position) {
        release_emitter releases(p_context);

        if (release_rules::needs_release(element_type) && !has_new_elements(value)) {
            //the release stores null in the old elements, which would also change the new ones if they are the same
            value_replacer(p_context).emit_if_other_place(target.address, source.address, [&] {
                p_context.set_position(position);
                p_context.share_functions.emit_elements(p_context.builder, element_type, source.address, source.length);
                p_context.flags.emit_if_set(variable, [&] { releases.emit_elements(element_type, target, position); });
                copy_elements(element_type, target, source);
            });

            return;
        }

        if (!release_rules::runs_destructor(element_type)) {
            p_context.flags.emit_if_set(variable, [&] { releases.emit_elements(element_type, target, position); });
            copy_elements(element_type, target, source);
            release_source(value, element_type, source);
            return;
        }

        //a destructor can use the target, so the old elements are no longer in it when they are released
        swap_elements(element_type, target, source, temporaries);

        if (!is_in_block(value) || p_context.flags.find_place(variable)) {
            p_context.flags.emit_if_set(variable, [&] { releases.emit_elements(element_type, source, position); });
            release_source(value, element_type, source);
        } else {
            releases.emit_array(*value.related_type_expression, source, position);
        }
    }

    void array_copy_emitter::emit(const ast_node &assignment) {
        const auto &target_node = assignment.get_child_node(0);
        const auto &value = assignment.get_child_node(1);
        const auto element_type = type_checker::get_original_type(*target_node.related_type_expression).get_element_type();
        const source_position position = function_context::get_position(*assignment.token);

        const auto target = array_reference_emitter(p_context).emit_checked(target_node);
        temporary_places temporaries(p_context, position);
        const auto source = emit_source(value, element_type, temporaries);
        check_lengths(target, source, position);
        replace_elements(value, element_type, target, source, temporaries, {}, position);
        temporaries.give_back();
    }

    void array_copy_emitter::emit_replacement(const ast_node &value, const type_expression &type, const register_number address, const variable_identity &variable, const source_position &position) {
        const auto element_type = type.get_element_type();
        temporary_places temporaries(p_context, position);
        const auto source = emit_source(value, element_type, temporaries);
        const emitted_array target = {.address = address, .length = p_context.builder.constants.integer(bytecode_type::i64, type.array_parts.front().size)};
        check_lengths(target, source, position);
        replace_elements(value, element_type, target, source, temporaries, variable, position);
        temporaries.give_back();
    }

    void array_copy_emitter::emit_first_value(const ast_node &value, const type_expression &written_type, const register_number address) {
        const auto type = type_checker::get_original_type(written_type);
        const auto element_type = type.get_element_type();
        const source_position position = function_context::get_position(*value.token);
        temporary_places temporaries(p_context, position);
        const auto source = emit_source(value, element_type, temporaries);

        if (has_new_elements(value)) {
            write_elements(type, address, source, position);
        } else {
            copy_first_value(type, address, source, position);
        }

        release_source(value, element_type, source);
        temporaries.give_back();
    }

    void array_copy_emitter::write_elements(const type_expression &type, const register_number address, const emitted_array &source, const source_position &position) {
        const emitted_array target = {.address = address, .length = p_context.builder.constants.integer(bytecode_type::i64, type.array_parts.front().size)};
        check_lengths(target, source, position);
        copy_elements(type.get_element_type(), target, source);
    }

    void array_copy_emitter::copy_first_value(const type_expression &type, const register_number address, const emitted_array &source, const source_position &position) {
        write_elements(type, address, source, position);
        p_context.set_position(position);
        p_context.share_functions.emit(p_context.builder, type, address);
    }
} // shade
