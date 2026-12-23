//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "declaration_emitter.hpp"

#include "../../ast/ast_node.hpp"
#include "../../ast/variable_identity.hpp"
#include "../../meta/module_definition.hpp"
#include "../../meta/variable_definition.hpp"
#include "../creation/zero_value_emitter.hpp"
#include "../function_context.hpp"
#include "../places/variable_emitter.hpp"
#include "assignment_emitter.hpp"

namespace shade {
    declaration_emitter::declaration_emitter(function_context &context) : p_context(context) {
    }

    bool declaration_emitter::needs_slot(const ast_node &node) {
        const auto &variable = node.variable;

        return variable.kind != variable_kind::module || variable.related_module->variables[variable.index].is_in_block;
    }

    void declaration_emitter::emit(const ast_node &node) {
        const auto &type = *node.related_type_expression;

        if (needs_slot(node)) {
            p_context.add_slot(node.variable, type);
        }

        if (node.get_child_node_count() > 0) {
            assignment_emitter(p_context).emit(node.get_child_node(0));
            return;
        }

        //the `place_emitter` only accepts a use of a variable, and not its declaration
        const auto place = variable_emitter(p_context).emit(node);
        p_context.builder.memory.store(place.address, zero_value_emitter(p_context).emit(type));
    }
} // shade
