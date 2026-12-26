//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "logical_emitter.hpp"

#include <shared/bytecode/bytecode_type.hpp>
#include <shared/bytecode/instruction_writer.hpp>

#include "../../ast/ast_node.hpp"
#include "../../compiler_exception.hpp"
#include "../../lang/ops_and_actions.hpp"
#include "../function_context.hpp"

namespace shade {
    logical_emitter::logical_emitter(function_context &context) : p_context(context) {
    }

    register_number logical_emitter::emit_binary(const ast_node &node, const bool deciding_value) {
        auto &builder = p_context.builder;
        const auto left = p_context.expressions.emit_register(node.get_child_node(0));
        const auto decided_result = builder.constants.boolean(deciding_value);
        const auto right_block = builder.add_block();
        const auto end_block = builder.add_block({bytecode_type::boolean});
        const jump_target to_right = {.block = right_block, .arguments = {}};
        const jump_target to_end = {.block = end_block, .arguments = {decided_result}};
        builder.block_ends.branch(left, deciding_value ? to_end : to_right, deciding_value ? to_right : to_end);

        builder.set_block(right_block);
        p_context.scopes.emit_optional_part([&] { builder.block_ends.jump(end_block, {p_context.expressions.emit_register(node.get_child_node(1))}); });

        builder.set_block(end_block);

        return builder.get_parameter(end_block, 0);
    }

    register_number logical_emitter::emit(const ast_node &node) {
        switch (get_operation_from_spelling(node.value)) {
            case ops_and_actions::logical_not: return p_context.builder.comparisons.logical_not(p_context.expressions.emit_register(node.get_child_node(1)));
            case ops_and_actions::logical_and: return emit_binary(node, false);
            case ops_and_actions::logical_or: return emit_binary(node, true);
            default: throw compiler_exception("logical_emitter: this is not a logical operation.");
        }
    }
} // shade
