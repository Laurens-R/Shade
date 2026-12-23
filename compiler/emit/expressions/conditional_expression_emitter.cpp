//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "conditional_expression_emitter.hpp"

#include "../../ast/ast_node.hpp"
#include "../function_context.hpp"
#include "../type_translator.hpp"

namespace shade {
    conditional_expression_emitter::conditional_expression_emitter(function_context &context) : p_context(context) {
    }

    emitted_value conditional_expression_emitter::emit(const ast_node &node) {
        auto &builder = p_context.builder;
        const auto condition = p_context.expressions.emit_register(node.get_argument_node(0));
        const auto first_block = builder.add_block();
        const auto second_block = builder.add_block();
        builder.block_ends.branch(condition, {.block = first_block, .arguments = {}}, {.block = second_block, .arguments = {}});

        builder.set_block(first_block);
        const auto first_value = p_context.expressions.emit_register(node.get_argument_node(1));
        const auto end_block = builder.add_block({type_translator::get_type(*node.related_type_expression)});
        builder.block_ends.jump(end_block, {first_value});

        builder.set_block(second_block);
        const auto second_value = p_context.expressions.emit_register(node.get_argument_node(2));
        builder.block_ends.jump(end_block, {second_value});

        builder.set_block(end_block);

        return {.value = builder.get_parameter(end_block, 0)};
    }
} // shade
