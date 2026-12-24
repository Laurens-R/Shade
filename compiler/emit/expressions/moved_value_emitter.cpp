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
#include "../../meta/type_expression.hpp"
#include "../conversions/conversion_emitter.hpp"
#include "../creation/first_value_emitter.hpp"
#include "../creation/zero_value_emitter.hpp"
#include "../function_context.hpp"
#include "../reference_emitter.hpp"
#include "../type_translator.hpp"
#include "conditional_expression_emitter.hpp"

namespace shade {
    moved_value_emitter::moved_value_emitter(function_context &context) : p_context(context) {
    }

    bool moved_value_emitter::is_automatic_conversion(const ast_node &node) {
        //one in the source starts with the name of its type
        return node.type == ast_node_types::conversion && node.token == node.get_child_node(0).token && type_translator::get_address_level(*node.get_child_node(0).related_type_expression) == 0;
    }

    bool moved_value_emitter::is_moved_from_place(const ast_node &node) {
        //`this` always refers to the same value
        return place_emitter::is_stored(node) && node.type != ast_node_types::this_reference;
    }

    register_number moved_value_emitter::emit_source(const ast_node &node, const type_expression &type) {
        if (type_translator::get_address_level(*node.related_type_expression) != type_translator::get_address_level(type)) {
            throw compiler_exception("moved_value_emitter: a value cannot be moved to another kind of value.");
        }

        return p_context.places.emit_storage(node);
    }

    bool moved_value_emitter::leaves_zero_value(const ast_node &node) const {
        if (node.type == ast_node_types::variable_reference && p_context.is_on_stack(node.variable)) {
            return false;
        }

        //only a variable of a module can have none, and then no function uses it
        return p_context.zeros.has_zero_value(*node.related_type_expression);
    }

    void moved_value_emitter::leave_behind(const ast_node &node, const register_number address) {
        const auto &type = *node.related_type_expression;

        if (leaves_zero_value(node)) {
            zero_value_emitter(p_context).emit_in_memory(type, address, function_context::get_position(*node.token));
        } else if (type.is_owned) {
            p_context.builder.memory.store(address, p_context.builder.constants.address(0));
        } else {
            p_context.flags.set(node.variable, false);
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

    std::vector<register_number> moved_value_emitter::emit_registers(const ast_node &node, const type_expression &type) {
        auto &builder = p_context.builder;

        if (is_automatic_conversion(node)) {
            const auto &value = node.get_child_node(0);
            const auto &value_type = *value.related_type_expression;

            return {conversion_emitter(p_context).convert(emit_registers(value, value_type).front(), value_type, type)};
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
