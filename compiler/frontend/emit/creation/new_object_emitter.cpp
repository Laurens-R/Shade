//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "new_object_emitter.hpp"

#include <algorithm>
#include <cstddef>
#include <utility>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/runtime_function.hpp>

#include "../../ast/ast_node.hpp"
#include "../../compiler_exception.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/function_definition.hpp"
#include "../../meta/source_position.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/type_expression.hpp"
#include "../../meta/variable_definition.hpp"
#include "../calls/function_call_emitter.hpp"
#include "../function_context.hpp"
#include "../lifetimes/release_rules.hpp"
#include "../temporary_places.hpp"
#include "../type_translator.hpp"
#include "first_value_emitter.hpp"
#include "initializer_list_emitter.hpp"
#include "zero_value_emitter.hpp"

namespace shade {
    new_object_emitter::new_object_emitter(function_context &context, std::function<void()> emit_before, const std::optional<source_position> &assignment) : p_context(context), p_emit_before(std::move(emit_before)), p_assignment(assignment) {
    }

    register_number new_object_emitter::emit_object(const ast_node &node, const type_expression &type, const std::function<void(register_number)> &emit_value, const std::optional<slot_number> flag) {
        auto &builder = p_context.builder;

        if (p_emit_before) {
            p_emit_before();
        }

        const auto size = builder.constants.integer(bytecode_type::i64, type.get_size());
        p_context.set_position(*node.token);
        const auto address = builder.calls.call_runtime(runtime_function::allocate, {size}).front();
        const auto null = builder.constants.address(0);

        if (flag) {
            builder.memory.store(builder.constants.slot_address(*flag), builder.comparisons.equal(address, null));
        }

        const auto has_memory = builder.comparisons.not_equal(address, null);
        const auto value_block = builder.add_block();
        const auto end = builder.add_block();
        builder.block_ends.branch(has_memory, {.block = value_block, .arguments = {}}, {.block = end, .arguments = {}});

        builder.set_block(value_block);
        p_context.scopes.emit_optional_part([&] { emit_value(address); });
        builder.block_ends.jump(end);
        builder.set_block(end);

        return address;
    }

    void new_object_emitter::keep_argument(const emitted_argument &argument, const slot_number flag) {
        if (!release_rules::needs_release(argument.type)) {
            return;
        }

        auto &builder = p_context.builder;
        const source_position position = function_context::get_position(*argument.node.token);

        if (argument.slot) {
            p_context.scopes.add_part(argument.type, *argument.slot, 0, flag, position);
            return;
        }

        const size_t size = get_size(bytecode_type::address);
        //an array needs its length to be released, and a function value the address of its object
        const bool needs_all_registers = argument.type.is_array() || argument.type.is_function();
        const auto slot = builder.add_slot(needs_all_registers ? address_with_length_size : size, size);
        const auto place = builder.constants.slot_address(slot);

        if (needs_all_registers) {
            first_value_emitter(p_context).store(place, argument.registers);
        } else {
            builder.memory.store(place, argument.registers.front());
        }

        p_context.scopes.add_part(argument.type, slot, 0, flag, position);
    }

    register_number new_object_emitter::emit_constructor(const ast_node &node, const ast_node &call) {
        const auto &constructor = *call.related_function_definition;
        function_call_emitter calls(p_context);
        std::optional<slot_number> flag;
        argument_handler after_argument;

        if (std::ranges::any_of(constructor.arguments, &release_rules::needs_release, &function_argument::type)) {
            flag = p_context.scopes.add_flag();
            after_argument = [&](const emitted_argument &argument) { keep_argument(argument, *flag); };
        }

        const auto arguments = calls.emit_constructor_arguments(call, after_argument);

        return emit_object(node, *call.related_type_expression, [&](const register_number address) { calls.call_constructor(call, address, arguments); }, flag);
    }

    register_number new_object_emitter::emit_list(const ast_node &node, const ast_node &list) {
        auto &builder = p_context.builder;
        const auto &type = *list.related_type_expression;
        const bool is_large = temporary_places::is_large(type);
        temporary_places temporaries(p_context, p_assignment.value_or(function_context::get_position(*node.token)));
        //the statement that releases the values can only use the address of a block if it is stored
        const auto slot = is_large ? builder.add_slot(address_size, address_size) : p_context.add_slot(type);
        const auto values = is_large ? temporaries.get_new_value(type) : builder.constants.slot_address(slot);
        std::optional<slot_number> flag;
        std::function<void(const variable_definition &, const source_position &)> after_field;

        if (std::ranges::any_of(type.type->fields, &release_rules::needs_release, &variable_definition::type_declaration)) {
            flag = p_context.scopes.add_flag();
            after_field = [&](const variable_definition &field, const source_position &position) { p_context.scopes.add_part(field.type_declaration, slot, field.offset, *flag, position, is_large); };

            if (is_large) {
                builder.memory.store(builder.constants.slot_address(slot), values);
            }
        }

        initializer_list_emitter(p_context).emit(list, type, values, after_field);

        const auto emit_value = [&](const register_number address) {
            first_value_emitter(p_context).copy(type, address, values);

            //without memory for the object, the values are still in the block
            if (flag) {
                temporaries.give_back();
            }
        };

        const auto object = emit_object(node, type, emit_value, flag);
        temporaries.give_back();

        return object;
    }

    register_number new_object_emitter::emit_alias(const ast_node &node, const ast_node &value) {
        const auto &type = *value.related_type_expression;
        //the value is calculated before there is memory for the object, as the values of a list are
        const auto result = p_context.expressions.emit_register(value);

        return emit_object(node, type, [&](const register_number address) {
            if (type_translator::get_storage(type) == storage_kind::in_memory) {
                first_value_emitter(p_context).copy(type, address, result);
            } else {
                p_context.builder.memory.store(address, result);
            }
        });
    }

    register_number new_object_emitter::emit_zero_value(const ast_node &node, const ast_node &value) {
        const auto &type = *value.related_type_expression;

        return emit_object(node, type, [&](const register_number address) { zero_value_emitter(p_context).emit_in_memory(type, address, function_context::get_position(*value.token)); });
    }

    register_number new_object_emitter::emit(const ast_node &node) {
        const auto &value = node.get_child_node(0);

        //this refuses a struct that is not supported yet
        type_translator::get_storage(*value.related_type_expression);

        switch (value.type) {
            case ast_node_types::function_call: return emit_constructor(node, value);
            case ast_node_types::conversion: return emit_alias(node, value);
            case ast_node_types::initializer_list: return type_translator::get_storage(*value.related_type_expression) == storage_kind::in_memory ? emit_list(node, value) : emit_alias(node, value);
            case ast_node_types::zero_value: return emit_zero_value(node, value);
            default: throw compiler_exception("new_object_emitter: this is not the value of a struct.");
        }
    }
} // shade
