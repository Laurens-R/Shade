//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "reference_assignment_emitter.hpp"

#include "../../ast/ast_node.hpp"
#include "../../meta/type_expression.hpp"
#include "../creation/first_value_emitter.hpp"
#include "../function_context.hpp"
#include "value_replacer.hpp"

namespace shade {
    reference_assignment_emitter::reference_assignment_emitter(function_context &context) : p_context(context) {
    }

    void reference_assignment_emitter::emit(const ast_node &node) {
        const auto &target = node.get_child_node(0);

        if (target.related_type_expression->is_owned) {
            value_replacer(p_context).emit(node);
            return;
        }

        const auto address = p_context.places.emit_storage(target);
        //the old address needs nothing, so this is the same as for a new reference
        first_value_emitter(p_context).emit(node.get_child_node(1), *target.related_type_expression, address);
    }
} // shade
