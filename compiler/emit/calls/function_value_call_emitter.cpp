//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include "function_value_call_emitter.hpp"

#include <vector>

#include "../../ast/ast_node.hpp"
#include "../../meta/function_type.hpp"
#include "../../meta/type_expression.hpp"
#include "../emitted_function.hpp"
#include "../expressions/function_value_emitter.hpp"
#include "../expressions/lambda_emitter.hpp"
#include "../function_context.hpp"
#include "../type_translator.hpp"
#include "argument_emitter.hpp"

namespace shade {
    function_value_call_emitter::function_value_call_emitter(function_context &context) : p_context(context) {
    }

    emitted_value function_value_call_emitter::emit(const ast_node &node, const std::optional<register_number> result_address) {
        auto &builder = p_context.builder;
        const auto &value = node.get_child_node(0);
        const auto &type = *value.related_type_expression->function;
        //a lambda that is called immediately is known, so only its struct is needed
        const bool is_lambda = value.type == ast_node_types::lambda;
        const auto function = is_lambda ? emitted_function{.object = lambda_emitter(p_context).emit_object(value)} : function_value_emitter(p_context).emit(value);

        if (!is_lambda) {
            p_context.set_position(*node.token);
            builder.checks.check_null(function.address);
        }

        std::vector<register_number> arguments;

        if (result_address) {
            arguments.push_back(*result_address);
        }

        argument_emitter(p_context).emit(node, type.parameter_types, arguments);
        arguments.push_back(function.object);
        p_context.set_position(*node.token);
        const auto results = is_lambda ? builder.calls.call(p_context.numbers.get_function(*value.related_function_definition), arguments) : builder.calls.call_address(function.address, builder.add_signature(type_translator::get_signature(type)), arguments);

        if (result_address) {
            return {.value = result_address, .size = std::nullopt};
        }

        if (results.empty()) {
            return {};
        }

        return {.value = results.front(), .size = results.size() > 1 ? std::optional(results.back()) : std::nullopt};
    }
} // shade
