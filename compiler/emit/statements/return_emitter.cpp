//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "return_emitter.hpp"

#include <vector>

#include <shared/bytecode/bytecode_number.hpp>

#include "../../ast/ast_node.hpp"
#include "../../meta/function_definition.hpp"
#include "../calls/argument_emitter.hpp"
#include "../creation/first_value_emitter.hpp"
#include "../function_context.hpp"

namespace shade {
    return_emitter::return_emitter(function_context &context) : p_context(context) {
    }

    void return_emitter::emit(const ast_node &node) {
        auto &builder = p_context.builder;

        if (node.get_child_node_count() == 0) {
            p_context.scopes.release_down_to(0);
            builder.block_ends.return_values();
            return;
        }

        const auto &value = node.get_child_node(1);
        const auto &type = p_context.function->return_type;
        std::vector<register_number> registers;

        if (p_context.result_address) {
            first_value_emitter(p_context).emit(value, type, *p_context.result_address);
        } else {
            argument_emitter(p_context).emit_value(value, type, registers);
        }

        p_context.scopes.release_down_to(0);
        builder.block_ends.return_values(registers);
    }
} // shade
