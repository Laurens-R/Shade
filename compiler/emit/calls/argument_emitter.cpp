//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "argument_emitter.hpp"

#include <cstddef>
#include <optional>

#include <shared/bytecode/c_type.hpp>

#include "../../ast/ast_node.hpp"
#include "../../meta/function_definition.hpp"
#include "../../meta/type_expression.hpp"
#include "../array_reference_emitter.hpp"
#include "../c_type_translator.hpp"
#include "../creation/first_value_emitter.hpp"
#include "../expressions/moved_value_emitter.hpp"
#include "../external_function_emitter.hpp"
#include "../function_context.hpp"
#include "../reference_emitter.hpp"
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
        } else if (node.type == ast_node_types::move) {
            registers.append_range(moved_value_emitter(p_context).emit_registers(node.get_child_node(0), type));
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

    void argument_emitter::emit_for_c(const ast_node &node, const type_expression &type, std::vector<register_number> &registers) {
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
        } else {
            emit_value(node, type, registers);
        }
    }

    type_expression argument_emitter::get_variable_type(const ast_node &node) {
        if (node.type == ast_node_types::null_value) {
            return {.pointer_count = 1};
        }

        const auto &type = *node.related_type_expression;

        return type.is_ref && !type.is_array() ? type.get_underlying_type() : type;
    }

    std::vector<c_value_type> argument_emitter::emit(const ast_node &call, const function_definition &function, std::vector<register_number> &registers, const argument_handler &after_argument) {
        const bool is_for_c = external_function_emitter::is_c_function(function);
        const size_t written_count = call.get_argument_node_count();

        for (size_t index = 0; index < function.arguments.size(); ++index) {
            const auto &parameter = function.arguments[index];
            const auto &value = index < written_count ? call.get_argument_node(index) : *parameter.default_value;

            if (is_for_c) {
                emit_for_c(value, parameter.type, registers);
            } else {
                emit_value(value, parameter.type, registers, after_argument);
            }
        }

        std::vector<c_value_type> variable_types;

        for (size_t index = function.arguments.size(); index < written_count; ++index) {
            const auto &value = call.get_argument_node(index);
            const auto type = get_variable_type(value);
            emit_for_c(value, type, registers);
            variable_types.push_back(value.type == ast_node_types::null_value ? c_type::address : c_type_translator::get_type(type));
        }

        return variable_types;
    }
} // shade
