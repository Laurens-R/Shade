//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "argument_emitter.hpp"

#include <algorithm>
#include <array>
#include <cstddef>
#include <optional>

#include <shared/bytecode/c_type.hpp>

#include "../../ast/ast_node.hpp"
#include "../../meta/function_definition.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_expression.hpp"
#include "../array_reference_emitter.hpp"
#include "../c_type_translator.hpp"
#include "../creation/first_value_emitter.hpp"
#include "../emitted_function.hpp"
#include "../expressions/function_value_emitter.hpp"
#include "../expressions/moved_value_emitter.hpp"
#include "../function_context.hpp"
#include "../reference_emitter.hpp"
#include "../texts/emitted_text.hpp"
#include "../texts/text_emitter.hpp"
#include "../type_translator.hpp"

namespace shade {
    argument_emitter::argument_emitter(function_context &context) : p_context(context) {
    }

    void argument_emitter::emit_value(const ast_node &node, const type_expression &type, std::vector<register_number> &registers, const argument_handler &after_argument) {
        const size_t first_index = registers.size();
        std::optional<slot_number> slot;

        if (type_translator::get_storage(type) == storage_kind::in_memory) {
            slot = p_context.add_slot(type);
            const auto address = p_context.builder.constants.slot_address(*slot);
            first_value_emitter(p_context).emit(node, type, address);
            registers.push_back(address);
        } else if (type_translator::is_text(type)) {
            const auto text = text_emitter(p_context).emit_kept(node);
            registers.append_range(std::array{text.address, text.length});
        } else if (node.type == ast_node_types::move) {
            registers.append_range(moved_value_emitter(p_context).emit_registers(node.get_child_node(0), type));
        } else if (type.is_function()) {
            const auto function = function_value_emitter(p_context).emit(node, type.is_owned);
            registers.append_range(std::array{function.address, function.object});
        } else if (type_translator::get_address_level(type) > 0) {
            registers.append_range(reference_emitter(p_context).emit(node, type));
        } else {
            registers.push_back(p_context.expressions.emit_register(node));
        }

        if (after_argument) {
            after_argument({.node = node, .type = type, .registers = {registers.begin() + static_cast<std::ptrdiff_t>(first_index), registers.end()}, .slot = slot});
        }
    }

    void argument_emitter::emit_defaults(const function_definition &function, std::vector<register_number> &registers) {
        for (const auto &parameter : function.arguments) {
            emit_value(*parameter.default_value, parameter.type, registers);
        }
    }

    void argument_emitter::emit_struct_with_texts_for_c(const ast_node &node, const type_expression &type, std::vector<register_number> &registers, const bool can_be_replaced) {
        first_value_emitter values(p_context);
        const auto source = can_be_replaced ? p_context.scopes.emit_temporary(node, type, [&](const register_number address) { values.emit(node, type, address); }) : p_context.places.emit(node);
        const auto copy = p_context.add_temporary(type);
        values.copy(type, copy, source);
        registers.push_back(copy);
    }

    void argument_emitter::emit_for_c(const ast_node &node, const type_expression &written_type, std::vector<register_number> &registers, const bool can_be_replaced) {
        const auto type = type_checker::get_exchanged_type(written_type);

        if (type.is_dynamic_array()) {
            //C does not get the length
            registers.push_back(array_reference_emitter(p_context).emit(node).address);
        } else if (type.is_array()) {
            //C can keep the address, so it gets that of the variable itself
            type_translator::get_storage(type);
            registers.push_back(p_context.places.emit(node));
        } else if (type.is_ref) {
            std::vector<register_number> address_and_size;
            emit_value(node, type, address_and_size);
            registers.push_back(address_and_size.front());
        } else if (type_translator::is_text(type)) {
            registers.push_back(text_emitter(p_context).emit_read(node, can_be_replaced).address);
        } else if (type_translator::get_storage(type) == storage_kind::in_memory && type.contains_string()) {
            emit_struct_with_texts_for_c(node, type, registers, can_be_replaced);
        } else {
            emit_value(node, type, registers);
        }
    }

    type_expression argument_emitter::get_variable_type(const ast_node &node) {
        if (type_checker::is_null(node)) {
            return {.pointer_count = 1};
        }

        const auto &type = *node.related_type_expression;

        return type.is_ref && !type.is_array() ? type.get_underlying_type() : type;
    }

    std::vector<c_value_type> argument_emitter::emit(const ast_node &call, const function_definition &function, std::vector<register_number> &registers, const argument_handler &after_argument) {
        const bool is_for_c = function.is_implemented_in_c();
        const size_t written_count = call.get_argument_node_count();
        const size_t argument_count = std::max(function.arguments.size(), written_count);
        const auto get_value = [&](const size_t index) -> const ast_node & { return index < written_count ? call.get_argument_node(index) : *function.arguments[index].default_value; };
        //the arguments in front of this one must keep their texts themselves
        size_t last_replacing_index = 0;

        for (size_t index = 1; is_for_c && index < argument_count; ++index) {
            if (text_emitter::can_replace_text(get_value(index))) {
                last_replacing_index = index;
            }
        }

        for (size_t index = 0; index < function.arguments.size(); ++index) {
            const auto &parameter = function.arguments[index];
            const auto &value = get_value(index);

            if (is_for_c) {
                emit_for_c(value, parameter.type, registers, index < last_replacing_index);
            } else {
                emit_value(value, parameter.type, registers, after_argument);
            }
        }

        std::vector<c_value_type> variable_types;

        for (size_t index = function.arguments.size(); index < written_count; ++index) {
            const auto &value = call.get_argument_node(index);
            const auto type = get_variable_type(value);
            emit_for_c(value, type, registers, index < last_replacing_index);
            variable_types.push_back(type_checker::is_null(value) ? c_type::address : c_type_translator::get_type(type));
        }

        return variable_types;
    }

    void argument_emitter::emit(const ast_node &call, const std::vector<type_expression> &parameter_types, std::vector<register_number> &registers) {
        for (size_t index = 0; index < parameter_types.size(); ++index) {
            emit_value(call.get_argument_node(index), parameter_types[index], registers);
        }
    }
} // shade
