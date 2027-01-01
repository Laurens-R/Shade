//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "first_value_emitter.hpp"

#include <cstddef>

#include <shared/bytecode/bytecode_type.hpp>

#include "../../ast/ast_node.hpp"
#include "../../compiler_exception.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/source_position.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_expression.hpp"
#include "../assignments/array_copy_emitter.hpp"
#include "../calls/function_call_emitter.hpp"
#include "../emitted_function.hpp"
#include "../expressions/conditional_expression_emitter.hpp"
#include "../expressions/function_value_emitter.hpp"
#include "../expressions/moved_value_emitter.hpp"
#include "../function_context.hpp"
#include "../reference_emitter.hpp"
#include "../simd/array_calculation_emitter.hpp"
#include "../texts/emitted_text.hpp"
#include "../texts/share_function_emitter.hpp"
#include "../texts/text_emitter.hpp"
#include "../type_translator.hpp"
#include "array_list_emitter.hpp"
#include "initializer_list_emitter.hpp"
#include "zero_value_emitter.hpp"

namespace shade {
    first_value_emitter::first_value_emitter(function_context &context) : p_context(context) {
    }

    void first_value_emitter::copy(const type_expression &type, const register_number target, const register_number source) {
        const size_t size = type.get_size();

        if (size > 0) {
            p_context.builder.memory.copy_memory(target, source, p_context.builder.constants.integer(bytecode_type::i64, size));
        }
    }

    void first_value_emitter::copy_and_share(const type_expression &type, const register_number target, const register_number source, const source_position &position) {
        copy(type, target, source);
        p_context.set_position(position);
        p_context.share_functions.emit(p_context.builder, type, target);
    }

    void first_value_emitter::emit_in_memory(const ast_node &node, const type_expression &type, const register_number address) {
        if (type_checker::is_array_calculation(node)) {
            return array_calculation_emitter(p_context).emit_first_value(node, type, address);
        }

        if (node.related_type_expression->is_dynamic_array()) {
            return array_copy_emitter(p_context).emit_first_value(node, type, address);
        }

        //a reference to a value, such as the result of a call, is not a new value
        if (type_translator::get_address_level(*node.related_type_expression) == 0) {
            //this can be an alias of which the target has the original type, or the other way around
            const auto &value_type = *node.related_type_expression;

            switch (node.type) {
                case ast_node_types::array_list: return array_list_emitter(p_context).emit(node, value_type, address);
                case ast_node_types::conversion: return emit_in_memory(node.get_child_node(0), type, address);
                case ast_node_types::function_call: static_cast<void>(function_call_emitter(p_context).emit(node, address)); return;
                case ast_node_types::initializer_list: return initializer_list_emitter(p_context).emit(node, value_type, address);
                case ast_node_types::zero_value: return zero_value_emitter(p_context).emit_in_memory(value_type, address, function_context::get_position(*node.token));
                case ast_node_types::conditional_expression:
                    conditional_expression_emitter(p_context).emit_branches(node, [&](const ast_node &branch) { emit_in_memory(branch, type, address); });
                    return;
                default:
                    if (!place_emitter::is_stored(node)) {
                        throw compiler_exception("first_value_emitter: this struct or array value is not supported yet.");
                    }
            }
        }

        copy_and_share(type, address, p_context.places.emit(node), function_context::get_position(*node.token));
    }

    void first_value_emitter::emit(const ast_node &node, const type_expression &type, const register_number address) {
        if (node.type == ast_node_types::move) {
            moved_value_emitter(p_context).emit(node.get_child_node(0), type, address);
        } else if (type_translator::get_storage(type) == storage_kind::in_memory) {
            emit_in_memory(node, type, address);
        } else if (type_translator::is_text(type)) {
            const auto text = text_emitter(p_context).emit_kept(node);
            store(address, {text.address, text.length});
        } else if (type.is_function()) {
            const auto function = function_value_emitter(p_context).emit(node, type.is_owned);
            store(address, {function.address, function.object});
        } else if (type_translator::get_address_level(type) > 0) {
            if (!type.is_owned) {
                p_context.scopes.keep_until_end_of_block(node, type);
            }

            store(address, reference_emitter(p_context).emit(node, type));
        } else if (function_call_emitter::is_constructor_call(node)) {
            static_cast<void>(function_call_emitter(p_context).emit(node, address));
        } else {
            store(address, {p_context.expressions.emit_register(node)});
        }
    }

    void first_value_emitter::store(const register_number address, const std::vector<register_number> &registers) {
        auto &memory = p_context.builder.memory;
        memory.store(address, registers.front());

        if (registers.size() > 1) {
            memory.store(address, registers.back(), address_size);
        }
    }
} // shade
