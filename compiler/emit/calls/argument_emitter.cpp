//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "argument_emitter.hpp"

#include <cstddef>

#include "../../ast/ast_node.hpp"
#include "../../meta/function_definition.hpp"
#include "../function_context.hpp"

namespace shade {
    argument_emitter::argument_emitter(function_context &context) : p_context(context) {
    }

    std::vector<register_number> argument_emitter::emit(const ast_node &call, const function_definition &function) {
        std::vector<register_number> arguments;

        for (size_t index = 0; index < function.arguments.size(); ++index) {
            const bool is_written = index < call.get_argument_node_count();
            arguments.push_back(p_context.expressions.emit_register(is_written ? call.get_argument_node(index) : *function.arguments[index].default_value));
        }

        return arguments;
    }
} // shade
