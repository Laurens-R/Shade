//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "assignment_emitter.hpp"

#include <format>

#include "../../ast/ast_node.hpp"
#include "../../compiler_exception.hpp"
#include "../../lang/ops_and_actions.hpp"
#include "compound_assignment_emitter.hpp"
#include "move_assignment_emitter.hpp"
#include "reference_assignment_emitter.hpp"
#include "value_assignment_emitter.hpp"

namespace shade {
    assignment_emitter::assignment_emitter(function_context &context) : p_context(context) {
    }

    void assignment_emitter::emit(const ast_node &node) {
        const auto operation = get_operation_from_spelling(node.value);

        if (operation == ops_and_actions::assignment) {
            return value_assignment_emitter(p_context).emit(node);
        }

        if (operation == ops_and_actions::reference_assignment) {
            return reference_assignment_emitter(p_context).emit(node);
        }

        if (operation == ops_and_actions::move_assignment) {
            return move_assignment_emitter(p_context).emit(node);
        }

        if (get_assigned_operation(operation) != ops_and_actions::unknown) {
            return compound_assignment_emitter(p_context).emit(node);
        }

        throw compiler_exception(std::format("assignment_emitter: the operator `{}` is not supported yet.", node.value.to_c_string()));
    }
} // shade
