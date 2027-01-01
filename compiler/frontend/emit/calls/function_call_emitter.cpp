//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "function_call_emitter.hpp"

#include "../../ast/ast_node.hpp"
#include "../../compiler_exception.hpp"
#include "../../meta/function_definition.hpp"
#include "../../meta/function_kind.hpp"
#include "../../meta/type_definition.hpp"
#include "../conversions/enum_conversion_emitter.hpp"
#include "../function_context.hpp"
#include "../lifetimes/release_rules.hpp"
#include "../reference_emitter.hpp"
#include "../texts/share_function_emitter.hpp"
#include "../type_translator.hpp"
#include "argument_emitter.hpp"
#include "function_value_call_emitter.hpp"
#include "method_call_emitter.hpp"

namespace shade {
    function_call_emitter::function_call_emitter(function_context &context) : p_context(context) {
    }

    bool function_call_emitter::is_constructor_call(const ast_node &node) {
        const auto *const function = node.related_function_definition;

        return node.type == ast_node_types::function_call && function != nullptr && function->kind == function_kind::constructor;
    }

    std::vector<register_number> function_call_emitter::write_call(const ast_node &node, const std::vector<register_number> &arguments, const std::vector<c_value_type> &variable_types) {
        const auto &function = *node.related_function_definition;
        p_context.set_position(*node.token);
        auto &calls = p_context.builder.calls;

        return function.is_external ? calls.call_external(p_context.numbers.get_external_function(function), arguments, variable_types) : calls.call(p_context.numbers.get_function(function), arguments);
    }

    emitted_value function_call_emitter::emit(const ast_node &node, std::optional<register_number> result_address) {
        if (node.is_function_value) {
            throw compiler_exception("function_call_emitter: the name of a function is not a call.");
        }

        //empty for the call of a value
        const auto *const function = node.related_function_definition;
        const bool is_constructor = is_constructor_call(node);
        const bool is_result_in_memory = is_constructor || type_translator::has_result_in_memory(function != nullptr ? function->return_type : *node.related_type_expression);

        if (is_result_in_memory && !result_address) {
            //this also refuses a struct that is not supported yet
            type_translator::get_storage(*node.related_type_expression);

            if (release_rules::needs_release(*node.related_type_expression)) {
                const auto address = p_context.scopes.emit_temporary(node, *node.related_type_expression, [&](const register_number place) { static_cast<void>(emit(node, place)); });

                return {.value = address, .size = std::nullopt};
            }

            result_address = p_context.scopes.add_temporary(node, *node.related_type_expression);
        }

        if (function == nullptr) {
            return function_value_call_emitter(p_context).emit(node, result_address);
        }

        std::vector<register_number> arguments;

        if (is_result_in_memory) {
            //for a constructor, this is also the address of `this`
            arguments.push_back(*result_address);
        }

        if (function->is_method && !is_constructor) {
            arguments.push_back(method_call_emitter(p_context).emit_this(node));
        }

        const auto variable_types = argument_emitter(p_context).emit(node, *function, arguments);
        auto results = write_call(node, arguments, variable_types);

        if (is_result_in_memory) {
            //C only passes on a text that it received, without counting it
            if (function->is_implemented_in_c()) {
                p_context.share_functions.emit(p_context.builder, function->return_type, *result_address);
            }

            return {.value = result_address, .size = std::nullopt};
        }

        if (results.empty()) {
            return {};
        }

        const auto &return_type = function->return_type;

        //only a value of Shade is certain to have a name
        if (function->is_external && type_translator::get_address_level(return_type) == 0 && return_type.type != nullptr && return_type.type->is_enum) {
            enum_conversion_emitter(p_context).check(results.front(), *return_type.type, *node.token);
        }

        //C only returns the address
        if (function->is_external && return_type.is_ref && results.size() == 1) {
            results.push_back(reference_emitter(p_context).emit_size(return_type));
        }

        return {.value = results.front(), .size = results.size() > 1 ? std::optional(results.back()) : std::nullopt};
    }

    std::vector<register_number> function_call_emitter::emit_constructor_arguments(const ast_node &node, const argument_handler &after_argument) {
        std::vector<register_number> arguments;
        argument_emitter(p_context).emit(node, *node.related_function_definition, arguments, after_argument);

        return arguments;
    }

    void function_call_emitter::call_constructor(const ast_node &node, const register_number address, const std::vector<register_number> &arguments) {
        std::vector<register_number> all_arguments = {address};
        all_arguments.append_range(arguments);
        write_call(node, all_arguments, {});
    }
} // shade
