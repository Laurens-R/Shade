//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "function_value_emitter.hpp"

#include <format>
#include <utility>
#include <vector>

#include <shared/bytecode/bytecode_type.hpp>

#include "../../ast/ast_node.hpp"
#include "../../compiler_exception.hpp"
#include "../../meta/function_definition.hpp"
#include "../../meta/type_expression.hpp"
#include "../calls/function_call_emitter.hpp"
#include "../function_context.hpp"
#include "../place_emitter.hpp"
#include "../type_translator.hpp"
#include "conditional_expression_emitter.hpp"
#include "lambda_emitter.hpp"
#include "moved_value_emitter.hpp"

namespace shade {
    function_value_emitter::function_value_emitter(function_context &context) : p_context(context) {
    }

    emitted_function function_value_emitter::emit_null() {
        auto &constants = p_context.builder.constants;
        const auto address = constants.address(0);

        return {.address = address, .object = constants.address(0)};
    }

    emitted_function function_value_emitter::emit_name(const function_definition &function) {
        auto &constants = p_context.builder.constants;
        const auto address = constants.function_address(p_context.numbers.get_function(function));

        return {.address = address, .object = constants.address(0)};
    }

    emitted_function function_value_emitter::emit_conditional(const ast_node &node, const bool has_owner) {
        const auto registers = conditional_expression_emitter(p_context).emit_registers(node, {bytecode_type::address, bytecode_type::address}, [&](const ast_node &branch) {
            const auto function = emit(branch, has_owner);

            return std::vector{function.address, function.object};
        });

        return {.address = registers.front(), .object = registers.back()};
    }

    emitted_function function_value_emitter::keep(const ast_node &node, const emitted_function &function, const bool has_owner) {
        if (const auto &type = *node.related_type_expression; type.is_owned && !has_owner) {
            p_context.scopes.add_temporary_object(node, type, function.object);
        }

        return function;
    }

    emitted_function function_value_emitter::load(const register_number storage) {
        auto &memory = p_context.builder.memory;
        const auto address = memory.load(bytecode_type::address, storage);

        return {.address = address, .object = memory.load(bytecode_type::address, storage, address_size)};
    }

    emitted_function function_value_emitter::emit(const ast_node &node, const bool has_owner) {
        //this refuses the types that are not supported yet. `null` has no type.
        if (node.related_type_expression != nullptr) {
            type_translator::get_storage(*node.related_type_expression);
        }

        if (node.is_function_value) {
            return emit_name(*node.related_function_definition);
        }

        if (place_emitter::is_stored(node) && !has_owner) {
            return load(p_context.places.emit_storage(node));
        }

        switch (node.type) {
            case ast_node_types::null_value:
            case ast_node_types::zero_value: return emit_null();
            case ast_node_types::conditional_expression: return emit_conditional(node, has_owner);
            case ast_node_types::function_call: {
                const auto result = function_call_emitter(p_context).emit(node);

                return keep(node, {.address = *result.value, .object = *result.size}, has_owner);
            }
            case ast_node_types::move: {
                const auto registers = moved_value_emitter(p_context).emit_registers(node.get_child_node(0), *node.related_type_expression);

                return keep(node, {.address = registers.front(), .object = registers.back()}, has_owner);
            }
            //an object has one owner, so it is always moved, also without `<-` after a `return`
            case ast_node_types::member_access:
            case ast_node_types::subscript:
            case ast_node_types::variable_reference: {
                const auto registers = moved_value_emitter(p_context).emit_registers(node, *node.related_type_expression);

                return {.address = registers.front(), .object = registers.back()};
            }
            case ast_node_types::lambda: return lambda_emitter(p_context).emit(node, has_owner);
            default: throw compiler_exception(std::format("function_value_emitter: an expression of kind {} is not a function.", std::to_underlying(node.type)));
        }
    }
} // shade
