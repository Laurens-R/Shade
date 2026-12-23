//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "exit_emitter.hpp"

#include <shared/bytecode/bytecode_type.hpp>

#include "../../ast/ast_node.hpp"
#include "../function_context.hpp"

namespace shade {
    exit_emitter::exit_emitter(function_context &context) : p_context(context) {
    }

    void exit_emitter::emit(const ast_node &node) {
        auto &builder = p_context.builder;
        const bool has_code = node.get_child_node_count() > 0;
        builder.block_ends.exit(has_code ? p_context.expressions.emit_register(node.get_child_node(1)) : builder.constants.integer(bytecode_type::i32, 0));
    }
} // shade
