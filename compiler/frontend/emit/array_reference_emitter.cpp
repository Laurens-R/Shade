//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#include "array_reference_emitter.hpp"

#include <format>
#include <utility>
#include <vector>

#include <shared/bytecode/bytecode_type.hpp>

#include "../ast/ast_node.hpp"
#include "../compiler_exception.hpp"
#include "../meta/type_checker.hpp"
#include "../meta/type_expression.hpp"
#include "calls/function_call_emitter.hpp"
#include "creation/new_array_emitter.hpp"
#include "expressions/conditional_expression_emitter.hpp"
#include "expressions/moved_value_emitter.hpp"
#include "function_context.hpp"
#include "reference_emitter.hpp"
#include "type_translator.hpp"

namespace shade {
    array_reference_emitter::array_reference_emitter(function_context &context) : p_context(context) {
    }

    emitted_array array_reference_emitter::load(const register_number storage) {
        auto &memory = p_context.builder.memory;
        const auto address = memory.load(bytecode_type::address, storage);

        return {.address = address, .length = memory.load(bytecode_type::i64, storage, address_size)};
    }

    emitted_array array_reference_emitter::emit_conditional(const ast_node &node, const bool has_owner) {
        const auto registers = conditional_expression_emitter(p_context).emit_registers(node, {bytecode_type::address, bytecode_type::i64}, [&](const ast_node &branch) {
            const auto array = emit(branch, has_owner);

            return std::vector{array.address, array.length};
        });

        return {.address = registers.front(), .length = registers.back()};
    }

    emitted_array array_reference_emitter::keep(const ast_node &node, const emitted_array &array, const bool has_owner) {
        if (!has_owner) {
            //a list for a `T[]` has the type of that reference, but it is a new array
            auto type = *node.related_type_expression;
            type.is_owned = true;
            type.array_parts.front().is_owned = true;
            p_context.scopes.add_temporary_object(node, type, array.address, array.length);
        }

        return array;
    }

    emitted_array array_reference_emitter::emit(const ast_node &node, const bool has_owner) {
        auto &constants = p_context.builder.constants;

        if (node.type == ast_node_types::null_value) {
            return {.address = constants.address(0), .length = constants.integer(bytecode_type::i64, 0)};
        }

        if (type_checker::is_null(node)) {
            return emit_conditional(node, has_owner);
        }

        const auto &type = *node.related_type_expression;
        //this also refuses the elements that are not supported yet
        type_translator::get_storage(type);

        if (!type.is_dynamic_array()) {
            const auto address = reference_emitter(p_context).emit_address(node, 1, false);

            return {.address = address, .length = constants.integer(bytecode_type::i64, *type_checker::get_known_element_count(type))};
        }

        if (place_emitter::is_stored(node) && !has_owner) {
            return load(p_context.places.emit_storage(node));
        }

        switch (node.type) {
            case ast_node_types::array_alloc:
            case ast_node_types::array_list: return keep(node, new_array_emitter(p_context).emit(node), has_owner);
            case ast_node_types::conditional_expression: return emit_conditional(node, has_owner);
            case ast_node_types::function_call: {
                const auto result = function_call_emitter(p_context).emit(node);
                const emitted_array array = {.address = *result.value, .length = *result.size};

                return type.is_owned ? keep(node, array, has_owner) : array;
            }
            case ast_node_types::member_access:
            case ast_node_types::move:
            case ast_node_types::subscript:
            case ast_node_types::variable_reference: {
                const auto &source = node.type == ast_node_types::move ? node.get_child_node(0) : node;
                const auto registers = moved_value_emitter(p_context).emit_registers(source, type);

                return {.address = registers.front(), .length = registers.back()};
            }
            case ast_node_types::zero_value: return {.address = constants.address(0), .length = constants.integer(bytecode_type::i64, 0)};
            default: throw compiler_exception(std::format("array_reference_emitter: an array of kind {} is not supported yet.", std::to_underlying(node.type)));
        }
    }

    emitted_array array_reference_emitter::emit_checked(const ast_node &node, const bool has_owner) {
        const auto array = emit(node, has_owner);

        if (type_checker::is_null(node) || node.related_type_expression->is_dynamic_array()) {
            p_context.set_position(*node.token);
            p_context.builder.checks.check_null(array.address);
        }

        return array;
    }
} // shade
