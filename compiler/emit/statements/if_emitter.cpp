//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "if_emitter.hpp"

#include <cstddef>

#include "../../ast/ast_node.hpp"
#include "../function_context.hpp"

namespace shade {
    if_emitter::if_emitter(function_context &context) : p_context(context) {
    }

    block_number if_emitter::get_end(std::optional<block_number> &end) {
        if (!end) {
            end = p_context.builder.add_block();
        }

        return *end;
    }

    void if_emitter::emit_part(const ast_node &part, std::optional<block_number> &end) {
        p_context.statements.emit_body(part);

        if (!p_context.builder.is_block_ended()) {
            p_context.builder.block_ends.jump(get_end(end));
        }
    }

    void if_emitter::emit(const std::span<const ast_node *const> parts) {
        auto &builder = p_context.builder;
        const auto start = builder.get_place();
        std::optional<block_number> end;

        for (size_t index = 0; index < parts.size(); ++index) {
            const auto &part = *parts[index];

            if (part.type == ast_node_types::conditional_else) {
                emit_part(part, end);
                continue;
            }

            const bool is_last = index + 1 == parts.size();
            const auto &condition_node = part.get_argument_node(0);
            const auto condition = index == 0 ? p_context.statements.emit_condition(condition_node) : p_context.statements.emit_optional_condition(condition_node, start);
            const auto body = builder.add_block();
            const auto if_false = is_last ? get_end(end) : builder.add_block();
            builder.block_ends.branch(condition, {.block = body, .arguments = {}}, {.block = if_false, .arguments = {}});

            builder.set_block(body);
            emit_part(part, end);

            if (!is_last) {
                builder.set_block(if_false);
            }
        }

        //without an end, the current block has ended, so the statements after the `if` are not emitted
        if (end) {
            builder.set_block(*end);
        }
    }
} // shade
