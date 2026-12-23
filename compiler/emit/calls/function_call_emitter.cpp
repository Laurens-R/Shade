//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "function_call_emitter.hpp"

#include <format>

#include "../../ast/ast_node.hpp"
#include "../../compiler_exception.hpp"
#include "../../meta/function_definition.hpp"
#include "../function_context.hpp"
#include "argument_emitter.hpp"

namespace shade {
    function_call_emitter::function_call_emitter(function_context &context) : p_context(context) {
    }

    emitted_value function_call_emitter::emit(const ast_node &node) {
        const auto *const function = node.related_function_definition;

        if (function == nullptr || node.is_function_value || function->is_method || function->is_external) {
            throw compiler_exception(std::format("function_call_emitter: this use of `{}` is not supported yet.", node.value.to_c_string()));
        }

        const auto arguments = argument_emitter(p_context).emit(node, *function);
        p_context.set_position(*node.token);
        const auto results = p_context.builder.calls.call(p_context.numbers.get_function(*function), arguments);

        if (results.empty()) {
            return {};
        }

        return {.value = results.front()};
    }
} // shade
