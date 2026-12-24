//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "while_emitter.hpp"

#include <optional>

#include <shared/bytecode/bytecode_number.hpp>

#include "../../ast/ast_node.hpp"
#include "../../ast/loop_condition.hpp"
#include "../function_context.hpp"
#include "../loop_blocks.hpp"

namespace shade {
    while_emitter::while_emitter(function_context &context) : p_context(context) {
    }

    void while_emitter::emit(const ast_node &node) {
        auto &builder = p_context.builder;
        const auto &condition = node.get_argument_node(0);
        const auto condition_block = builder.add_block();
        builder.block_ends.jump(condition_block);
        builder.set_block(condition_block);

        block_number body{};
        loop_blocks loop = {.next_pass = condition_block, .end = std::nullopt, .scope_count = p_context.scopes.get_count()};

        if (is_endless_condition(condition)) {
            body = builder.add_block();
            builder.block_ends.jump(body);
        } else {
            const auto value = p_context.statements.emit_loop_condition(condition);
            body = builder.add_block();
            loop.end = builder.add_block();
            builder.block_ends.branch(value, {.block = body, .arguments = {}}, {.block = *loop.end, .arguments = {}});
        }

        builder.set_block(body);
        p_context.loops.push_back(loop);
        p_context.statements.emit_body(node);
        //a `break` can have added the end
        const auto end = p_context.loops.back().end;
        p_context.loops.pop_back();

        if (!builder.is_block_ended()) {
            builder.block_ends.jump(condition_block);
        }

        //without an end, the current block has ended, so the statements after the loop are not emitted
        if (end) {
            builder.set_block(*end);
        }
    }
} // shade
