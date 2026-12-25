//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "statement_emitter.hpp"

#include <cstddef>
#include <vector>

#include "../ast/ast_node.hpp"
#include "../meta/type_expression.hpp"
#include "array_reference_emitter.hpp"
#include "assignments/assignment_emitter.hpp"
#include "assignments/declaration_emitter.hpp"
#include "calls/function_call_emitter.hpp"
#include "function_context.hpp"
#include "reference_emitter.hpp"
#include "statements/exit_emitter.hpp"
#include "statements/for_emitter.hpp"
#include "statements/foreach_emitter.hpp"
#include "statements/if_emitter.hpp"
#include "statements/loop_exit_emitter.hpp"
#include "statements/return_emitter.hpp"
#include "statements/while_emitter.hpp"
#include "type_translator.hpp"

namespace shade {
    statement_emitter::statement_emitter(function_context &context) : p_context(context) {
    }

    void statement_emitter::emit_unused(const ast_node &node) {
        const auto *const type = node.related_type_expression;

        if (type != nullptr && type->is_dynamic_array()) {
            //nobody uses the elements, so it does not matter whether it is null
            static_cast<void>(array_reference_emitter(p_context).emit(node));
        } else if (type != nullptr && type->is_owned && !type->is_function()) {
            //nobody uses the object, so it does not matter whether it is null
            static_cast<void>(reference_emitter(p_context).emit_address(node, type_translator::get_address_level(*type), false));
        } else if (node.type == ast_node_types::function_call && (type == nullptr || !(type_translator::is_text(*type) || type->is_function()))) {
            //a reference is not followed
            static_cast<void>(function_call_emitter(p_context).emit(node));
        } else {
            p_context.expressions.emit(node);
        }
    }

    void statement_emitter::emit_single(const ast_node &node) {
        p_context.scopes.open_statement();

        switch (node.type) {
            case ast_node_types::assignment: assignment_emitter(p_context).emit(node); break;
            case ast_node_types::exit_statement: exit_emitter(p_context).emit(node); break;
            case ast_node_types::return_statement: return_emitter(p_context).emit(node); break;
            case ast_node_types::variable_definition: declaration_emitter(p_context).emit(node); break;
            default: emit_unused(node);
        }

        p_context.scopes.close();
    }

    register_number statement_emitter::emit_condition(const ast_node &node) {
        p_context.scopes.open_statement();
        const auto condition = p_context.expressions.emit_register(node);
        p_context.scopes.close();

        return condition;
    }

    register_number statement_emitter::emit_optional_condition(const ast_node &node, const code_place &place_before) {
        p_context.scopes.open_optional_statement(place_before);
        const auto condition = p_context.expressions.emit_register(node);
        p_context.scopes.close();

        return condition;
    }

    register_number statement_emitter::emit_loop_condition(const ast_node &node) {
        p_context.scopes.open_pass();
        const auto condition = p_context.expressions.emit_register(node);
        p_context.scopes.close();

        return condition;
    }

    void statement_emitter::emit(const ast_node &node) {
        switch (node.type) {
            case ast_node_types::block: return emit_body(node);
            case ast_node_types::break_statement: return loop_exit_emitter(p_context).emit_break();
            case ast_node_types::continue_statement: return loop_exit_emitter(p_context).emit_continue();
            case ast_node_types::empty: return;
            case ast_node_types::loop_for: return for_emitter(p_context).emit(node);
            case ast_node_types::loop_foreach: return foreach_emitter(p_context).emit(node);
            case ast_node_types::loop_while: return while_emitter(p_context).emit(node);
            default: emit_single(node);
        }
    }

    void statement_emitter::emit_all(const std::span<const ast_node *const> statements) {
        p_context.scopes.open_block();
        emit_in_block(statements);
        p_context.scopes.close();
    }

    void statement_emitter::emit_in_block(const std::span<const ast_node *const> statements) {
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
