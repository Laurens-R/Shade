//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "value_assignment_emitter.hpp"

#include "../../ast/ast_node.hpp"
#include "../function_context.hpp"

namespace shade {
    value_assignment_emitter::value_assignment_emitter(function_context &context) : p_context(context) {
    }

    void value_assignment_emitter::emit(const ast_node &node) {
        const auto place = p_context.places.emit(node.get_child_node(0));
        const auto value = p_context.expressions.emit_register(node.get_child_node(1));
        p_context.builder.memory.store(place.address, value);
    }
} // shade
