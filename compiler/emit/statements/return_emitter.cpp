//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "return_emitter.hpp"

#include "../../ast/ast_node.hpp"
#include "../function_context.hpp"

namespace shade {
    return_emitter::return_emitter(function_context &context) : p_context(context) {
    }

    void return_emitter::emit(const ast_node &node) {
        if (node.get_child_node_count() == 0) {
            p_context.builder.block_ends.return_values();
            return;
        }

        const auto value = p_context.expressions.emit_register(node.get_child_node(1));
        p_context.builder.block_ends.return_values({value});
    }
} // shade
