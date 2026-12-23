//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "for_emitter.hpp"

#include "../../ast/ast_node.hpp"
#include "../function_context.hpp"
#include "../loop_blocks.hpp"

namespace shade {
    for_emitter::for_emitter(function_context &context) : p_context(context) {
    }

    void for_emitter::emit(const ast_node &node) {
        auto &builder = p_context.builder;
        p_context.statements.emit(node.get_argument_node(0));

        const auto condition_block = builder.add_block();
        builder.block_ends.jump(condition_block);
        builder.set_block(condition_block);

        const auto condition = p_context.expressions.emit_register(node.get_argument_node(1));
        const auto body = builder.add_block();
        const auto update = builder.add_block();
        const auto end = builder.add_block();
        builder.block_ends.branch(condition, {.block = body, .arguments = {}}, {.block = end, .arguments = {}});

        builder.set_block(body);
        p_context.loops.push_back({.next_pass = update, .end = end});
        p_context.statements.emit_body(node);
        p_context.loops.pop_back();

        if (!builder.is_block_ended()) {
            builder.block_ends.jump(update);
        }

        builder.set_block(update);
        p_context.statements.emit(node.get_argument_node(2));
        builder.block_ends.jump(condition_block);
        builder.set_block(end);
    }
} // shade
