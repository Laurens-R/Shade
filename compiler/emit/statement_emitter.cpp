//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "statement_emitter.hpp"

#include <cstddef>
#include <vector>

#include "../ast/ast_node.hpp"
#include "assignments/assignment_emitter.hpp"
#include "assignments/declaration_emitter.hpp"
#include "function_context.hpp"
#include "statements/exit_emitter.hpp"
#include "statements/for_emitter.hpp"
#include "statements/if_emitter.hpp"
#include "statements/loop_exit_emitter.hpp"
#include "statements/return_emitter.hpp"
#include "statements/while_emitter.hpp"

namespace shade {
    statement_emitter::statement_emitter(function_context &context) : p_context(context) {
    }

    void statement_emitter::emit(const ast_node &node) {
        switch (node.type) {
            case ast_node_types::assignment: return assignment_emitter(p_context).emit(node);
            case ast_node_types::block: return emit_body(node);
            case ast_node_types::break_statement: return loop_exit_emitter(p_context).emit_break();
            case ast_node_types::continue_statement: return loop_exit_emitter(p_context).emit_continue();
            case ast_node_types::empty: return;
            case ast_node_types::exit_statement: return exit_emitter(p_context).emit(node);
            case ast_node_types::loop_for: return for_emitter(p_context).emit(node);
            case ast_node_types::loop_while: return while_emitter(p_context).emit(node);
            case ast_node_types::return_statement: return return_emitter(p_context).emit(node);
            case ast_node_types::variable_definition: return declaration_emitter(p_context).emit(node);
            //the value of an expression is not used
            default: p_context.expressions.emit(node);
        }
    }

    void statement_emitter::emit_all(const std::span<const ast_node *const> statements) {
        size_t index = 0;

        while (index < statements.size() && !p_context.builder.is_block_ended()) {
            if (statements[index]->type != ast_node_types::conditional) {
                emit(*statements[index]);
                ++index;
                continue;
            }

            size_t end_index = index + 1;

            while (end_index < statements.size() && (statements[end_index]->type == ast_node_types::conditional_else_if || statements[end_index]->type == ast_node_types::conditional_else)) {
                ++end_index;
            }

            if_emitter(p_context).emit(statements.subspan(index, end_index - index));
            index = end_index;
        }
    }

    void statement_emitter::emit_body(const ast_node &node) {
        std::vector<const ast_node *> statements;

        for (size_t index = 0; index < node.get_child_node_count(); ++index) {
            statements.push_back(&node.get_child_node(index));
        }

        emit_all(statements);
    }
} // shade
