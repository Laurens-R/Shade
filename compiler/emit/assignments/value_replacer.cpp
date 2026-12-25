//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "value_replacer.hpp"

#include <optional>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/runtime_error_kind.hpp>
#include <shared/bytecode/runtime_function.hpp>

#include "../../ast/ast_node.hpp"
#include "../../ast/variable_identity.hpp"
#include "../../lang/spelling.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/source_position.hpp"
#include "../../meta/type_expression.hpp"
#include "../array_reference_emitter.hpp"
#include "../creation/first_value_emitter.hpp"
#include "../creation/new_array_emitter.hpp"
#include "../creation/new_object_emitter.hpp"
#include "../emitted_function.hpp"
#include "../expressions/conditional_expression_emitter.hpp"
#include "../expressions/function_value_emitter.hpp"
#include "../expressions/lambda_emitter.hpp"
#include "../expressions/moved_value_emitter.hpp"
#include "../function_context.hpp"
#include "../lifetimes/release_emitter.hpp"
#include "../lifetimes/release_rules.hpp"
#include "../place_emitter.hpp"
#include "../reference_emitter.hpp"
#include "../temporary_places.hpp"
#include "../texts/emitted_text.hpp"
#include "../texts/share_function_emitter.hpp"
#include "../texts/text_emitter.hpp"
#include "../type_translator.hpp"
#include "array_copy_emitter.hpp"
#include "moved_array_replacer.hpp"
#include "value_assignment_emitter.hpp"
#include "zero_value_replacer.hpp"

namespace shade {
    value_replacer::value_replacer(function_context &context) : p_context(context) {
    }

    void value_replacer::change_owner(const type_expression &type, const register_number address, const std::function<void()> &emit_change, const source_position &position) {
        release_emitter releases(p_context);

        if (type.is_array()) {
            const auto array = array_reference_emitter(p_context).load(address);
            emit_change();
            releases.emit_array(type, array, position);
            return;
        }

        const auto object = p_context.builder.memory.load(bytecode_type::address, address, type.is_function() ? address_size : 0);
        emit_change();

        if (type.is_function()) {
            releases.emit_function(object, position);
        } else {
            releases.emit_object(type, object, position);
        }
    }

    void value_replacer::release_object(const type_expression &type, const register_number address, const source_position &position) {
        change_owner(type, address, [&] { release_emitter::store_null(p_context.builder, type, address); }, position);
    }

    value_replacer::owner_place value_replacer::get_owner_place(const ast_node &target, const type_expression &type) const {
        if (target.type == ast_node_types::variable_reference && p_context.is_on_stack(target.variable)) {
            return owner_place::local_variable;
        }

        if (place_emitter::is_in_variable(target)) {
            return owner_place::variable;
        }

        return release_rules::can_own(type, p_context.places.get_container_type(target)) ? owner_place::owned_object : owner_place::object;
    }

    bool value_replacer::runs_other_code(const ast_node &value, const type_expression &type) const {
        if (release_rules::runs_destructor(type)) {
            return true;
        }

        if (value.type != ast_node_types::alloc && value.type != ast_node_types::array_alloc) {
            return false;
        }

        //the values of a list are calculated before the old object is released
        if (value.type == ast_node_types::alloc && value.get_child_node(0).type == ast_node_types::initializer_list) {
            return false;
        }

        auto created_type = type.get_underlying_type();

        while (created_type.is_array()) {
            created_type = created_type.get_element_type();
        }

        return p_context.zeros.needs_constructor(created_type);
    }

    void value_replacer::store_object(const type_expression &type, const register_number address, const std::vector<register_number> &registers, const bool can_have_object, const source_position &position) {
        const auto store = [&] { first_value_emitter(p_context).store(address, registers); };

        if (can_have_object) {
            change_owner(type, address, store, position);
        } else {
            store();
        }
    }

    slot_number value_replacer::watch_target(const register_number address, const source_position &position) {
        auto &builder = p_context.builder;
        const auto slot = builder.add_slot(sizeof(watched_place), alignof(watched_place));
        const auto place = builder.constants.slot_address(slot);
        p_context.set_position(position);
        builder.calls.call_runtime(runtime_function::start_watch, {place, address});

        return slot;
    }

    void value_replacer::check_target(const slot_number watched_place, const source_position &position) {
        auto &builder = p_context.builder;
        const auto place = builder.constants.slot_address(watched_place);
        p_context.set_position(position);
        const auto exists = builder.calls.call_runtime(runtime_function::end_watch, {place}).front();
        builder.checks.check(exists, runtime_error_kind::target_released);
    }

    void value_replacer::replace_object(const ast_node &value, const type_expression &type, const register_number address, const owner_place place, const source_position &position) {
        const bool is_seen = place != owner_place::local_variable && runs_other_code(value, type);
        const bool can_be_lost = place == owner_place::owned_object || (is_seen && place == owner_place::object);
        std::optional<slot_number> watched_place;

        const auto release = [&] {
            if (can_be_lost) {
                watched_place = watch_target(address, position);
            }

            release_object(type, address, position);
        };

        const auto store = [&](const std::vector<register_number> &registers) {
            if (watched_place) {
                check_target(*watched_place, position);
            }

            store_object(type, address, registers, is_seen, position);
        };

        switch (value.type) {
            case ast_node_types::conditional_expression:
                conditional_expression_emitter(p_context).emit_branches(value, [&](const ast_node &branch) { replace_object(branch, type, address, place, position); });
                return;
            case ast_node_types::null_value:
                release_object(type, address, position);
                return;
            case ast_node_types::alloc: {
                //the old object is gone before there is memory for the new one
                const auto object = new_object_emitter(p_context, release, position).emit(value);
                store({object, reference_emitter(p_context).emit_size(type)});
                return;
            }
            case ast_node_types::array_alloc:
            case ast_node_types::array_list: {
                const auto array = new_array_emitter(p_context, release, position).emit(value);
                store({array.address, array.length});
                return;
            }
            case ast_node_types::lambda: {
                const auto function = lambda_emitter(p_context, release, position).emit(value, true);
                store({function.address, function.object});
                return;
            }
            default: {
                std::vector<register_number> registers;

                if (type.is_function()) {
                    const auto function = function_value_emitter(p_context).emit(value, true);
                    registers = {function.address, function.object};
                } else {
                    registers = reference_emitter(p_context).emit(value, type);
                }

                release();
                store(registers);
            }
        }
    }

    bool value_replacer::replaces_elements(const ast_node &assignment, const type_expression &type) {
        const auto &value = assignment.get_child_node(1);
        const bool copies_array = assignment.value == spelling::variables::assignment && value.related_type_expression->is_dynamic_array();

        return copies_array && (release_rules::runs_destructor(type) || !array_copy_emitter::has_new_elements(value));
    }

    bool value_replacer::copies_value(const ast_node &assignment) {
        const auto &value = assignment.get_child_node(1);

        return assignment.value == spelling::variables::assignment && !value.related_type_expression->is_dynamic_array() && !value_assignment_emitter::has_new_value(value);
    }

    void value_replacer::emit_if_other_place(const register_number target, const register_number source, const std::function<void()> &emit_code) {
        auto &builder = p_context.builder;
        const auto is_other_place = builder.comparisons.not_equal(target, source);
        const auto code = builder.add_block();
        const auto end = builder.add_block();
        builder.block_ends.branch(is_other_place, {.block = code, .arguments = {}}, {.block = end, .arguments = {}});

        builder.set_block(code);
        emit_code();
        builder.block_ends.jump(end);
        builder.set_block(end);
    }

    void value_replacer::replace_with_copy(const type_expression &type, const register_number address, const register_number source, const variable_identity &variable, const source_position &position) {
        //the release stores null in the old value, which would also change the new one if they are the same
        emit_if_other_place(address, source, [&] {
            //both can have the same texts, so these are shared before the old value is released
            p_context.set_position(position);
            p_context.share_functions.emit(p_context.builder, type, source);
            p_context.flags.emit_if_set(variable, [&] { release_emitter(p_context).emit(type, address, position); });
            first_value_emitter(p_context).copy(type, address, source);
        });
    }

    bool value_replacer::moves_array(const ast_node &assignment, const type_expression &type) {
        return assignment.value == spelling::variables::move_assignment && type.contains_fixed_array();
    }

    void value_replacer::replace_text(const ast_node &assignment, const register_number address, const source_position &position) {
        const auto &value = assignment.get_child_node(1);
        text_emitter texts(p_context);
        const auto text = assignment.value == spelling::variables::move_assignment ? texts.emit_moved(value) : texts.emit_kept(value);
        store_text(text, address, position);
    }

    void value_replacer::store_text(const emitted_text &text, const register_number address, const source_position &position) {
        //only now, because the code of the new value can have moved or replaced the old one
        const auto old_text = p_context.builder.memory.load(bytecode_type::address, address);
        release_emitter(p_context).emit_text(old_text, position);
        first_value_emitter(p_context).store(address, {text.address, text.length});
    }

    void value_replacer::replace_value(const ast_node &assignment, const type_expression &type) {
        const auto &target = assignment.get_child_node(0);
        const auto variable = p_context.fields.get_identity(target);
        const auto address = p_context.places.emit(target);
        const source_position position = function_context::get_position(*assignment.token);

        if (type_translator::is_text(type)) {
            replace_text(assignment, address, position);
            return;
        }

        const bool is_first_value = p_context.fields.is_first_value(target);

        if (!is_first_value && replaces_elements(assignment, type)) {
            array_copy_emitter(p_context).emit_replacement(assignment.get_child_node(1), type, address, variable, position);
            p_context.flags.set(variable, true);
            return;
        }

        if (moves_array(assignment, type)) {
            moved_array_replacer(p_context, variable, position, place_emitter::is_in_variable(target)).emit(assignment.get_child_node(1), type, address, !is_first_value);
            p_context.flags.set(variable, true);
            return;
        }

        if (!is_first_value && copies_value(assignment)) {
            replace_with_copy(type, address, p_context.places.emit(assignment.get_child_node(1)), variable, position);
            p_context.flags.set(variable, true);
            return;
        }

        temporary_places temporaries(p_context, position);
        const auto temporary = temporaries.get_new_value(type);
        emit_new_value(assignment, type, temporary);

        if (is_first_value) {
            first_value_emitter(p_context).copy(type, address, temporary);
        } else {
            store_value(type, address, temporary, temporaries, variable, position);
        }

        temporaries.give_back();
        p_context.flags.set(variable, true);
    }

    void value_replacer::store_value(const type_expression &type, const register_number address, const register_number new_value, temporary_places &temporaries, const variable_identity &variable, const source_position &position) {
        first_value_emitter values(p_context);
        const auto release = [&](const register_number old_value) {
            p_context.flags.emit_if_set(variable, [&] { release_emitter(p_context).emit(type, old_value, position); });
        };

        //the target becomes the owner of the new value, so the temporary place is not released
        if (!release_rules::runs_destructor(type)) {
            release(address);
            values.copy(type, address, new_value);
            return;
        }

        //a destructor can use the target, so the old value is no longer in it when that is released
        const auto old_value = temporaries.get_old_value(type);
        values.copy(type, old_value, address);
        values.copy(type, address, new_value);
        release(old_value);
    }

    void value_replacer::emit_new_value(const ast_node &assignment, const type_expression &type, const register_number address) {
        const auto &value = assignment.get_child_node(1);

        if (assignment.value == spelling::variables::move_assignment) {
            moved_value_emitter(p_context).emit(value, type, address);
        } else {
            first_value_emitter(p_context).emit(value, type, address);
        }
    }

    void value_replacer::emit_declaration(const ast_node &declaration, const register_number address) {
        const auto &type = *declaration.related_type_expression;
        const auto *const assignment = declaration.get_child_node_count() > 0 ? &declaration.get_child_node(0) : nullptr;
        const auto &token = assignment != nullptr ? *assignment->token : *declaration.token;
        const source_position position = function_context::get_position(token);

        if (assignment == nullptr) {
            zero_value_replacer(p_context, position).emit(type, address);
            return;
        }

        if (type.is_owned) {
            replace_object(assignment->get_child_node(1), type, address, owner_place::variable, position);
            return;
        }

        //the value can be `null`, which has no type
        if (type_translator::is_text(type)) {
            replace_text(*assignment, address, position);
            return;
        }

        if (replaces_elements(*assignment, type)) {
            array_copy_emitter(p_context).emit_replacement(assignment->get_child_node(1), type, address, {}, position);
            return;
        }

        //nothing has moved a variable before its declaration
        if (moves_array(*assignment, type)) {
            moved_array_replacer(p_context, {}, position, true).emit(assignment->get_child_node(1), type, address, true);
            return;
        }

        if (copies_value(*assignment)) {
            replace_with_copy(type, address, p_context.places.emit(assignment->get_child_node(1)), {}, position);
            return;
        }

        temporary_places temporaries(p_context, position);
        const auto temporary = temporaries.get_new_value(type);
        emit_new_value(*assignment, type, temporary);
        store_value(type, address, temporary, temporaries, {}, position);
        temporaries.give_back();
    }

    void value_replacer::emit(const ast_node &assignment) {
        const auto &target = assignment.get_child_node(0);
        const auto &type = *target.related_type_expression;

        //`=` changes the object, and not the owner
        if (!type.is_owned || assignment.value == spelling::variables::assignment) {
            replace_value(assignment, type.get_underlying_type());
            return;
        }

        //this refuses the types that are not supported yet
        type_translator::get_storage(type);
        const auto address = p_context.places.emit_storage(target);
        replace_object(assignment.get_child_node(1), type, address, get_owner_place(target, type), function_context::get_position(*assignment.token));
    }
} // shade
