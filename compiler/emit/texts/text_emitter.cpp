//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "text_emitter.hpp"

#include <cstddef>
#include <format>
#include <utility>
#include <vector>

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/runtime_error_kind.hpp>
#include <shared/bytecode/runtime_function.hpp>

#include "../../ast/ast_node.hpp"
#include "../../compiler_exception.hpp"
#include "../../meta/constant_evaluator.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_definition.hpp"
#include "../../meta/type_expression.hpp"
#include "../calls/function_call_emitter.hpp"
#include "../expressions/conditional_expression_emitter.hpp"
#include "../expressions/moved_value_emitter.hpp"
#include "../function_context.hpp"
#include "../place_emitter.hpp"
#include "../reference_emitter.hpp"
#include "../type_translator.hpp"
#include "constant_texts.hpp"
#include "loose_text_emitter.hpp"
#include "substring_emitter.hpp"
#include "text_count_emitter.hpp"
#include "text_join_emitter.hpp"

namespace shade {
    namespace {
        bool is_text_of_c(const type_expression &type) {
            return type.pointer_count == 1 && !type.is_array() && type.type != nullptr && type.type->primitive_type == primitive_types::u8;
        }
    }

    text_emitter::text_emitter(function_context &context) : p_context(context) {
    }

    bool text_emitter::can_replace_text(const ast_node &node) {
        switch (node.type) {
            case ast_node_types::alloc:
            case ast_node_types::array_alloc:
            case ast_node_types::function_call:
            case ast_node_types::initializer_list:
            case ast_node_types::move:
            case ast_node_types::zero_value: return true;
            default: break;
        }

        for (size_t index = 0; index < node.get_child_node_count(); ++index) {
            if (can_replace_text(node.get_child_node(index))) {
                return true;
            }
        }

        for (size_t index = 0; index < node.get_argument_node_count(); ++index) {
            if (can_replace_text(node.get_argument_node(index))) {
                return true;
            }
        }

        return false;
    }

    std::optional<std::optional<cstring>> text_emitter::find_constant(const ast_node &node) {
        const auto *value = &node;

        while (value->type == ast_node_types::conversion && type_translator::is_text(*value->related_type_expression) && type_translator::get_address_level(*value->get_child_node(0).related_type_expression) == 0) {
            value = &value->get_child_node(0);
        }

        if (value->type == ast_node_types::null_value) {
            return std::optional<cstring>{};
        }

        if (!constant_evaluator::is_constant(*value)) {
            return std::nullopt;
        }

        //not every constant is calculated during compilation, such as a comparison, or a `+` with null, which is a runtime error
        const auto text = constant_evaluator::evaluate_text(*value);

        if (!text) {
            return std::nullopt;
        }

        return *text;
    }

    bool text_emitter::is_constant(const ast_node &node) {
        return find_constant(node).has_value();
    }

    bool text_emitter::is_moved(const ast_node &node, const text_use use) const {
        if (type_translator::get_address_level(moved_value_emitter(p_context).get_moved_type(node)) > 0) {
            return false;
        }

        const bool is_own_variable = node.type == ast_node_types::variable_reference && p_context.is_on_stack(node.variable);

        return use == text_use::move || (use == text_use::give_back && is_own_variable);
    }

    emitted_text text_emitter::emit_constant(const std::optional<cstring> &text) {
        auto &constants = p_context.builder.constants;

        if (!text) {
            return {.address = constants.address(0), .length = constants.integer(bytecode_type::i64, 0)};
        }

        const auto value = text->to_std_string_view();

        return {.address = constants.data_address(p_context.texts.get_number(value)), .length = constants.integer(bytecode_type::i64, value.size()), .can_be_null = false};
    }

    emitted_text text_emitter::emit_text_of_c(const ast_node &node) {
        auto &builder = p_context.builder;
        const auto source = reference_emitter(p_context).emit_address(node.get_child_node(0), 1, true);
        const auto place = p_context.add_temporary(node.related_type_expression->get_underlying_type());
        p_context.set_position(*node.token);
        const auto has_memory = builder.calls.call_runtime(runtime_function::create_text_of_c, {place, source}).front();
        builder.checks.check(has_memory, runtime_error_kind::no_memory_left);

        return load(place);
    }

    emitted_text text_emitter::emit_conversion(const ast_node &node, const text_use use) {
        const auto &value = node.get_child_node(0);
        const auto &type = *value.related_type_expression;

        if (type_translator::is_text(type.get_underlying_type())) {
            //the value between the parentheses is only used, and not moved
            return emit(value, use == text_use::move || use == text_use::give_back ? text_use::keep : use);
        }

        if (is_text_of_c(type)) {
            return finish_new(node, emit_text_of_c(node), use);
        }

        const auto text = loose_text_emitter(p_context).create_text(emit_loose(node, use), function_context::get_position(*node.token));

        return finish_new(node, text, use);
    }

    bool text_emitter::is_loose_conversion(const ast_node &node) {
        if (node.type != ast_node_types::conversion || !type_translator::is_text(*node.related_type_expression)) {
            return false;
        }

        const auto &type = *node.get_child_node(0).related_type_expression;

        return !type_translator::is_text(type.get_underlying_type()) && !is_text_of_c(type);
    }

    emitted_text text_emitter::emit_loose(const ast_node &conversion, const text_use use) {
        const auto &value = conversion.get_child_node(0);
        const auto &type = *value.related_type_expression;
        moved_value_emitter moved_values(p_context);

        const auto emit_number = [&] {
            if (use == text_use::move && moved_values.is_automatic_conversion(conversion)) {
                return moved_values.emit_registers(value, moved_values.get_moved_type(value)).front();
            }

            if (use == text_use::give_back && moved_values.returns_captured_variable(conversion)) {
                return moved_values.emit_returned_registers(value, type).front();
            }

            return p_context.expressions.emit_register(value);
        };

        return loose_text_emitter(p_context).emit(emit_number(), type, function_context::get_position(*conversion.token));
    }

    void text_emitter::add_temporary(const ast_node &node, const emitted_text &text) {
        p_context.scopes.add_temporary_object(node, node.related_type_expression->get_underlying_type(), text.address);
    }

    emitted_text text_emitter::finish_new(const ast_node &node, const emitted_text &text, const text_use use) {
        if (use == text_use::read || use == text_use::read_later) {
            add_temporary(node, text);
        }

        return text;
    }

    emitted_text text_emitter::share(const ast_node &node, const emitted_text &text) {
        const auto share_function = p_context.text_counts.get_share_function();
        p_context.set_position(*node.token);
        p_context.builder.calls.call(share_function, {text.address});

        return text;
    }

    emitted_text text_emitter::emit_stored(const ast_node &node, const text_use use) {
        const auto address = p_context.places.emit(node);
        const auto text = load(address);

        if (is_moved(node, use)) {
            moved_value_emitter(p_context).leave_behind(node, address);

            return text;
        }

        return use == text_use::read ? text : finish_new(node, share(node, text), use);
    }

    emitted_text text_emitter::emit(const ast_node &node, const text_use use) {
        if (const auto constant = find_constant(node)) {
            return emit_constant(*constant);
        }

        if (node.type == ast_node_types::move) {
            return finish_new(node, emit(node.get_child_node(0), text_use::move), use);
        }

        //each branch is moved on its own, also if the result would be a reference
        const bool are_branches_moved = use == text_use::move && node.type == ast_node_types::conditional_expression;

        if (place_emitter::is_stored(node) || (!type_checker::is_null(node) && !are_branches_moved && type_translator::get_address_level(*node.related_type_expression) > 0)) {
            return emit_stored(node, use);
        }

        switch (node.type) {
            case ast_node_types::conditional_expression: {
                const auto registers = conditional_expression_emitter(p_context).emit_registers(node, {bytecode_type::address, bytecode_type::i64}, [&](const ast_node &branch) {
                    const auto text = emit(branch, use);

                    return std::vector{text.address, text.length};
                });

                return {.address = registers.front(), .length = registers.back()};
            }
            case ast_node_types::conversion: return emit_conversion(node, use);
            case ast_node_types::function_call: {
                const auto result = function_call_emitter(p_context).emit(node);

                return finish_new(node, {.address = *result.value, .length = *result.size}, use);
            }
            case ast_node_types::operation: return finish_new(node, text_join_emitter(p_context).emit(node), use);
            case ast_node_types::substring: return finish_new(node, substring_emitter(p_context).emit(node), use);
            case ast_node_types::zero_value: return emit_constant(std::nullopt);
            default: throw compiler_exception(std::format("text_emitter: a string of kind {} is not supported yet.", std::to_underlying(node.type)));
        }
    }

    emitted_text text_emitter::load(const register_number address) {
        auto &memory = p_context.builder.memory;
        const auto text = memory.load(bytecode_type::address, address);

        return {.address = text, .length = memory.load(bytecode_type::i64, address, address_size)};
    }

    emitted_text text_emitter::emit_read(const ast_node &node, const bool can_be_replaced) {
        return emit(node, can_be_replaced ? text_use::read_later : text_use::read);
    }

    emitted_text text_emitter::emit_checked(const ast_node &node, const bool can_be_replaced) {
        const auto text = emit_read(node, can_be_replaced);
        p_context.set_position(*node.token);
        p_context.builder.checks.check_null(text.address);

        return text;
    }

    emitted_text text_emitter::emit_operand(const ast_node &node, const bool can_be_replaced) {
        return is_loose_conversion(node) && !is_constant(node) ? emit_loose(node, text_use::read) : emit_read(node, can_be_replaced);
    }

    emitted_text text_emitter::emit_stored_operand(const ast_node &node, const register_number address, const bool can_be_replaced) {
        const auto text = load(address);

        return can_be_replaced ? finish_new(node, share(node, text), text_use::read_later) : text;
    }

    emitted_text text_emitter::emit_moved_read(const ast_node &node) {
        return finish_new(node, emit(node, text_use::move), text_use::read);
    }

    emitted_text text_emitter::emit_kept(const ast_node &node) {
        return emit(node, text_use::keep);
    }

    emitted_text text_emitter::emit_moved(const ast_node &node) {
        return emit(node, text_use::move);
    }

    emitted_text text_emitter::emit_returned(const ast_node &node) {
        return emit(node, text_use::give_back);
    }

    emitted_text text_emitter::emit_returned_read(const ast_node &node) {
        return finish_new(node, emit(node, text_use::give_back), text_use::read);
    }
} // shade
