//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "foreach_emitter.hpp"

#include <cstddef>

#include <shared/bytecode/bytecode_type.hpp>

#include "../../ast/ast_node.hpp"
#include "../../lexer/language_token.hpp"
#include "../../meta/type_checker.hpp"
#include "../../meta/type_expression.hpp"
#include "../array_reference_emitter.hpp"
#include "../assignments/array_copy_emitter.hpp"
#include "../conversions/conversion_emitter.hpp"
#include "../conversions/reference_conversion_emitter.hpp"
#include "../creation/element_loop.hpp"
#include "../creation/first_value_emitter.hpp"
#include "../emitted_function.hpp"
#include "../expressions/function_value_emitter.hpp"
#include "../function_context.hpp"
#include "../reference_emitter.hpp"
#include "../texts/character_loop_emitter.hpp"
#include "../texts/emitted_text.hpp"
#include "../texts/loose_text_emitter.hpp"
#include "../texts/share_function_emitter.hpp"
#include "../texts/text_emitter.hpp"
#include "../type_translator.hpp"

namespace shade {
    foreach_emitter::foreach_emitter(function_context &context) : p_context(context) {
    }

    void foreach_emitter::emit_variable(const ast_node &variable, const type_expression &element_type, const register_number element) {
        auto &memory = p_context.builder.memory;
        const auto &type = *variable.related_type_expression;
        const auto value_type = element_type.get_underlying_type();
        const size_t level = type_translator::get_address_level(type);
        const size_t element_level = type_translator::get_address_level(element_type);
        const auto target = *p_context.find_address(variable.variable);

        if (type.is_array()) {
            emit_array_variable(variable, element_type, element);
            return;
        }

        if (type.is_function()) {
            const auto function = function_value_emitter(p_context).load(element);
            first_value_emitter(p_context).store(target, {function.address, function.object});
            return;
        }

        const bool is_same_type = level > 1 || type.has_underlying_type(value_type);
        const bool is_value_read = level == 0 || !is_same_type;
        const bool is_address_tested = !is_same_type && reference_conversion_emitter::uses_address(element_type, type.get_underlying_type());

        //the address of the element itself, or the one that it contains
        auto address = element_type.is_function() ? function_value_emitter(p_context).load(element).address : element;

        if (element_level > 0 && level <= element_level) {
            address = memory.load(bytecode_type::address, element);

            if (is_value_read && !is_address_tested && element_type.is_ref) {
                p_context.set_position(*variable.token);
                p_context.builder.checks.check_null(address);
            }
        }

        const auto position = function_context::get_position(*variable.token);

        if (level == 0 && type_translator::get_storage(type) == storage_kind::in_memory) {
            first_value_emitter(p_context).copy_and_share(type, target, address, position);
            p_context.scopes.add_variable(variable.variable, type, position);
            return;
        }

        if (level == 0 && type_translator::is_text(type) && type_translator::is_text(value_type)) {
            p_context.set_position(position);
            p_context.share_functions.emit(p_context.builder, type, address);
            emit_text_variable(variable, text_emitter(p_context).load(address));
            return;
        }

        if (is_value_read && type_translator::is_text(type.get_underlying_type())) {
            const auto value = memory.load(type_translator::get_type(value_type), address);
            emit_text_variable(variable, loose_text_emitter(p_context).emit(value, value_type, position));
            return;
        }

        if (is_value_read) {
            const auto convert_value = [&] {
                //only the address of a string is needed to know whether it is null
                const auto register_type = type_translator::is_text(value_type) ? bytecode_type::address : type_translator::get_type(value_type);

                return conversion_emitter(p_context).convert(memory.load(register_type, address), value_type, type);
            };

            const auto converted = is_address_tested ? p_context.builder.comparisons.not_equal(address, p_context.builder.constants.address(0)) : convert_value();

            if (level == 0) {
                memory.store(target, converted);
                return;
            }

            //a `const ref` to another type refers to the converted value
            address = p_context.add_temporary(type.get_underlying_type());
            memory.store(address, converted);
        }

        memory.store(target, address);

        if (type.is_ref) {
            memory.store(target, reference_emitter(p_context).emit_size(type), address_size);
        }
    }

    void foreach_emitter::emit_text_variable(const ast_node &variable, const emitted_text &text) {
        const auto &type = *variable.related_type_expression;
        const auto target = *p_context.find_address(variable.variable);
        const auto position = function_context::get_position(*variable.token);
        first_value_emitter values(p_context);

        const auto store_text = [&](const register_number address) {
            const auto kept_text = loose_text_emitter(p_context).create_text(text, position);
            values.store(address, {kept_text.address, kept_text.length});
        };

        if (type_translator::get_address_level(type) == 0) {
            store_text(target);
            p_context.scopes.add_variable(variable.variable, type, position);
            return;
        }

        //a `const ref` to another type refers to the converted value, which exists until the end of the pass
        const auto address = p_context.scopes.emit_temporary(variable, type.get_underlying_type(), store_text);
        values.store(target, {address, reference_emitter(p_context).emit_size(type)});
    }

    void foreach_emitter::emit_array_variable(const ast_node &variable, const type_expression &element_type, const register_number element) {
        const auto &type = *variable.related_type_expression;
        const auto target = *p_context.find_address(variable.variable);
        const auto position = function_context::get_position(*variable.token);
        first_value_emitter values(p_context);

        if (!type.is_dynamic_array() && !element_type.is_dynamic_array()) {
            values.copy_and_share(type, target, element, position);
            p_context.scopes.add_variable(variable.variable, type, position);
            return;
        }

        const auto array = element_type.is_dynamic_array() ? array_reference_emitter(p_context).load(element) : emitted_array{.address = element, .length = p_context.builder.constants.integer(bytecode_type::i64, element_type.array_parts.front().size)};

        if (type.is_dynamic_array()) {
            values.store(target, {array.address, array.length});
            return;
        }

        p_context.set_position(position);
        p_context.builder.checks.check_null(array.address);
        array_copy_emitter(p_context).copy_first_value(type, target, array, position);
        p_context.scopes.add_variable(variable.variable, type, position);
    }

    std::function<emitted_array()> foreach_emitter::emit_dynamic_array(const ast_node &node) {
        if (!place_emitter::is_stored(node)) {
            const auto array = array_reference_emitter(p_context).emit_checked(node);

            return [array] { return array; };
        }

        //the body can replace the array, so only the place where it is stored stays the same
        const auto storage = p_context.places.emit_storage(node);

        return [this, &node, storage] {
            const auto array = array_reference_emitter(p_context).load(storage);
            p_context.set_position(*node.token);
            p_context.builder.checks.check_null(array.address);

            return array;
        };
    }

    void foreach_emitter::emit_text_loop(const ast_node &node) {
        const auto &variable = node.get_argument_node(0);
        const auto &text = node.get_argument_node(1);
        const auto &type = *variable.related_type_expression;
        p_context.scopes.open_statement();
        p_context.add_variable(variable.variable, type);

        character_loop_emitter(p_context).emit(text, [&](const register_number character) {
            p_context.scopes.open_pass();

            if (type_translator::is_text(type)) {
                emit_text_variable(variable, loose_text_emitter(p_context).emit_character(character, function_context::get_position(*variable.token)));
            } else {
                p_context.builder.memory.store(*p_context.find_address(variable.variable), character);
            }

            p_context.statements.emit_body(node);
            p_context.scopes.close();
        });

        p_context.scopes.close();
    }

    void foreach_emitter::emit(const ast_node &node) {
        const auto &variable = node.get_argument_node(0);
        const auto &array = node.get_argument_node(1);
        const auto array_type = type_checker::get_original_type(*array.related_type_expression);

        if (!array_type.is_array() && type_translator::is_text(array_type.get_underlying_type())) {
            emit_text_loop(node);
            return;
        }

        //this refuses the types that are not supported yet
        type_translator::get_storage(array_type);
        type_translator::get_storage(*variable.related_type_expression);

        //a temporary array exists until the loop ends, because the variable can refer to its elements
        p_context.scopes.open_statement();
        const auto element_type = array_type.get_element_type();
        register_number address{};

        const auto emit_pass = [&](const register_number index) {
            //a variable with a copy of a text must be released after each pass
            p_context.scopes.open_pass();
            emit_variable(variable, element_type, p_context.builder.constants.element_address(address, index, element_type.get_size()));
            p_context.statements.emit_body(node);
            p_context.scopes.close();
        };

        if (array_type.is_dynamic_array()) {
            const auto read_array = emit_dynamic_array(array);
            p_context.add_variable(variable.variable, *variable.related_type_expression);

            const auto emit_length = [&] {
                const auto current = read_array();
                address = current.address;

                return current.length;
            };

            element_loop(p_context).emit(emit_length, emit_pass);
        } else {
            address = p_context.places.emit(array);
            p_context.add_variable(variable.variable, *variable.related_type_expression);
            element_loop(p_context).emit(array_type.array_parts.front().size, emit_pass);
        }

        p_context.scopes.close();
    }
} // shade
