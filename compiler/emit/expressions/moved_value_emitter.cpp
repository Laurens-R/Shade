//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "moved_value_emitter.hpp"

#include <cstddef>

#include <shared/bytecode/bytecode_type.hpp>

#include "../../ast/ast_node.hpp"
#include "../../compiler_exception.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/source_position.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_expression.hpp"
#include "../calls/argument_emitter.hpp"
#include "../conversions/conversion_emitter.hpp"
#include "../creation/first_value_emitter.hpp"
#include "../creation/zero_value_emitter.hpp"
#include "../emitted_function.hpp"
#include "../function_context.hpp"
#include "../lifetimes/release_emitter.hpp"
#include "../reference_emitter.hpp"
#include "../texts/emitted_text.hpp"
#include "../texts/text_emitter.hpp"
#include "../type_translator.hpp"
#include "conditional_expression_emitter.hpp"
#include "function_value_emitter.hpp"

namespace shade {
    moved_value_emitter::moved_value_emitter(function_context &context) : p_context(context) {
    }

    bool moved_value_emitter::is_automatic_conversion(const ast_node &node) const {
        //one in the source starts with the name of its type
        return node.type == ast_node_types::conversion && node.token == node.get_child_node(0).token && type_translator::get_address_level(get_moved_type(node.get_child_node(0))) == 0;
    }

    bool moved_value_emitter::is_moved_from_place(const ast_node &node) {
        //`this` always refers to the same value
        return place_emitter::is_stored(node) && node.type != ast_node_types::this_reference;
    }

    type_expression moved_value_emitter::get_moved_type(const ast_node &node) const {
        return type_checker::get_moved_type(node, p_context.function);
    }

    register_number moved_value_emitter::emit_source(const ast_node &node, const type_expression &type) {
        if (type_translator::get_address_level(get_moved_type(node)) != type_translator::get_address_level(type)) {
            throw compiler_exception("moved_value_emitter: a value cannot be moved to another kind of value.");
        }

        return type_checker::refers_to_plain_variable(node, p_context.function) ? p_context.places.emit(node) : p_context.places.emit_storage(node);
    }

    bool moved_value_emitter::leaves_zero_value(const ast_node &node) const {
        if (node.type == ast_node_types::variable_reference && p_context.is_on_stack(node.variable) && !p_context.flags.is_captured_by_reference(node.variable)) {
            return false;
        }

        //only a variable of a module can have none, and then no function uses it
        return p_context.zeros.has_zero_value(get_moved_type(node));
    }

    void moved_value_emitter::leave_without_value(const ast_node &node, const type_expression &type, const register_number address) {
        if (type.is_owned || type_translator::is_text(type)) {
            release_emitter::store_null(p_context.builder, type, address);
        } else {
            p_context.flags.set(node.variable, false);
        }
    }

    void moved_value_emitter::leave_behind(const ast_node &node, const register_number address) {
        const auto type = get_moved_type(node);

        if (leaves_zero_value(node)) {
            zero_value_emitter(p_context).emit_in_memory(type, address, function_context::get_position(*node.token));
        } else {
            leave_without_value(node, type, address);
        }
    }

    void moved_value_emitter::emit(const ast_node &node, const type_expression &type, const register_number address) {
        if (node.type == ast_node_types::conditional_expression) {
            conditional_expression_emitter(p_context).emit_branches(node, [&](const ast_node &branch) { emit(branch, type, address); });
            return;
        }

        first_value_emitter values(p_context);

        if (type_translator::get_storage(type) != storage_kind::in_memory) {
            values.store(address, emit_registers(node, type));
            return;
        }

        if (!is_moved_from_place(node)) {
            values.emit(node, type, address);
            return;
        }

        const auto source = emit_source(node, type);
        values.copy(type, address, source);
        leave_behind(node, source);
    }

    void moved_value_emitter::emit_returned(const ast_node &node, const type_expression &type, const register_number address) {
        const bool is_reference = type_translator::get_address_level(*node.related_type_expression) > 0;

        if (node.type == ast_node_types::conditional_expression && !is_reference) {
            conditional_expression_emitter(p_context).emit_branches(node, [&](const ast_node &branch) { emit_returned(branch, type, address); });
        } else if (node.type == ast_node_types::variable_reference && !is_reference && p_context.is_on_stack(node.variable)) {
            const auto source = p_context.places.emit_storage(node);
            first_value_emitter(p_context).copy(type, address, source);
            leave_behind(node, source);
        } else {
            first_value_emitter(p_context).emit(node, type, address);
        }
    }

    bool moved_value_emitter::returns_captured_variable(const ast_node &node) const {
        //a reference is copied, and what it refers to stays the same
        if (node.related_type_expression == nullptr || type_translator::get_address_level(*node.related_type_expression) > 0) {
            return false;
        }

        if (node.type == ast_node_types::conditional_expression) {
            return returns_captured_variable(node.get_argument_node(1)) || returns_captured_variable(node.get_argument_node(2));
        }

        if (node.type == ast_node_types::conversion) {
            return is_automatic_conversion(node) && returns_captured_variable(node.get_child_node(0));
        }

        return node.type == ast_node_types::variable_reference && p_context.is_on_stack(node.variable) && p_context.flags.is_captured_by_reference(node.variable);
    }

    std::vector<register_number> moved_value_emitter::emit_returned_registers(const ast_node &node, const type_expression &type) {
        if (type_translator::is_text(type)) {
            const auto text = text_emitter(p_context).emit_returned(node);

            return {text.address, text.length};
        }

        //nothing notices that any other variable still has its value
        if (!returns_captured_variable(node)) {
            std::vector<register_number> registers;
            argument_emitter(p_context).emit_value(node, type, registers);

            return registers;
        }

        if (node.type == ast_node_types::conditional_expression) {
            return conditional_expression_emitter(p_context).emit_registers(node, type_translator::get_register_types(type), [&](const ast_node &branch) { return emit_returned_registers(branch, type); });
        }

        if (node.type == ast_node_types::conversion) {
            const auto &value = node.get_child_node(0);
            const auto &value_type = *value.related_type_expression;
            const auto returned_value = type_translator::is_text(value_type) ? text_emitter(p_context).emit_returned_read(value).address : emit_returned_registers(value, value_type).front();

            return {conversion_emitter(p_context).convert(returned_value, value_type, type)};
        }

        return emit_registers(node, type);
    }

    std::vector<register_number> moved_value_emitter::emit_function(const ast_node &node, const type_expression &type) {
        function_value_emitter functions(p_context);

        if (!is_moved_from_place(node)) {
            const auto function = functions.emit(node, type.is_owned);

            return {function.address, function.object};
        }

        const auto source = emit_source(node, type);
        const auto function = functions.load(source);
        leave_behind(node, source);

        return {function.address, function.object};
    }

    std::vector<register_number> moved_value_emitter::emit_registers(const ast_node &node, const type_expression &type) {
        auto &builder = p_context.builder;

        if (type_translator::is_text(type)) {
            const auto text = text_emitter(p_context).emit_moved(node);

            return {text.address, text.length};
        }

        if (is_automatic_conversion(node)) {
            const auto &value = node.get_child_node(0);
            const auto value_type = get_moved_type(value);
            //nothing else releases a text that is converted
            const auto moved_value = type_translator::is_text(value_type) ? text_emitter(p_context).emit_moved_read(value).address : emit_registers(value, value_type).front();

            return {conversion_emitter(p_context).convert(moved_value, value_type, type)};
        }

        if (node.type == ast_node_types::conditional_expression) {
            const auto address = p_context.add_temporary(type);
            emit(node, type, address);
            std::vector<register_number> registers;
            size_t offset = 0;

            for (const auto register_type : type_translator::get_register_types(type)) {
                registers.push_back(builder.memory.load(register_type, address, offset));
                offset += get_size(register_type);
            }

            return registers;
        }

        if (type.is_function()) {
            return emit_function(node, type);
        }

        const bool is_address = type_translator::get_address_level(type) > 0;

        if (!is_moved_from_place(node)) {
            return is_address ? reference_emitter(p_context).emit(node, type) : std::vector{p_context.expressions.emit_register(node)};
        }

        const auto source = emit_source(node, type);
        std::vector registers = {builder.memory.load(is_address ? bytecode_type::address : type_translator::get_type(type), source)};

        if (type.is_dynamic_array()) {
            registers.push_back(builder.memory.load(bytecode_type::i64, source, address_size));
        }

        leave_behind(node, source);

        if (type_translator::get_storage(type) == storage_kind::reference && !type.is_dynamic_array()) {
            registers.push_back(reference_emitter(p_context).emit_size(type));
        }

        return registers;
    }

    register_number moved_value_emitter::emit_owned_address(const ast_node &node) {
        const auto source = p_context.places.emit_storage(node);
        const auto address = p_context.builder.memory.load(bytecode_type::address, source);
        leave_behind(node, source);

        return address;
    }
} // shade
