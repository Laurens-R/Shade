//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "method_call_emitter.hpp"

#include "../../ast/ast_node.hpp"
#include "../function_context.hpp"
#include "../places/this_emitter.hpp"

namespace shade {
    method_call_emitter::method_call_emitter(function_context &context) : p_context(context) {
    }

    register_number method_call_emitter::emit_this(const ast_node &call) {
        if (call.get_child_node_count() == 0) {
            return this_emitter(p_context).emit();
        }

        return p_context.places.emit(call.get_child_node(0));
    }
} // shade
