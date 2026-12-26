//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "conditional_expression_emitter.hpp"

#include <optional>

#include "../../ast/ast_node.hpp"
#include "../../meta/type_expression.hpp"
#include "../function_context.hpp"
#include "../type_translator.hpp"

namespace shade {
    conditional_expression_emitter::conditional_expression_emitter(function_context &context) : p_context(context) {
    }

    std::vector<register_number> conditional_expression_emitter::emit_blocks(const ast_node &node, const std::vector<bytecode_type> &types, const branch_function &emit_branch, const bool is_end_block_first) {
        auto &builder = p_context.builder;
        const auto condition = p_context.expressions.emit_register(node.get_argument_node(0));
        const auto first_block = builder.add_block();
        const auto second_block = builder.add_block();
        std::optional<block_number> end_block;

        if (is_end_block_first) {
            end_block = builder.add_block(types);
        }

        builder.block_ends.branch(condition, {.block = first_block, .arguments = {}}, {.block = second_block, .arguments = {}});

        const auto emit_block = [&](const block_number block, const ast_node &branch) {
            std::vector<register_number> values;
            builder.set_block(block);
            p_context.scopes.emit_optional_part([&] { values = emit_branch(branch); });

            if (!end_block) {
                end_block = builder.add_block(types);
            }

            builder.block_ends.jump(*end_block, values);
        };

        emit_block(first_block, node.get_argument_node(1));
        emit_block(second_block, node.get_argument_node(2));
        builder.set_block(*end_block);
        std::vector<register_number> results;

        for (size_t index = 0; index < types.size(); ++index) {
            results.push_back(builder.get_parameter(*end_block, index));
        }

        return results;
    }

    emitted_value conditional_expression_emitter::emit(const ast_node &node) {
        //a struct or fixed array only has an address, so nothing is copied
        const auto types = type_translator::get_register_types(node.related_type_expression->get_underlying_type());
        const auto values = emit_blocks(node, types, [this](const ast_node &branch) { return std::vector{p_context.expressions.emit_register(branch)}; }, false);

        return {.value = values.front(), .size = std::nullopt};
    }

    std::vector<register_number> conditional_expression_emitter::emit_registers(const ast_node &node, const std::vector<bytecode_type> &types, const branch_function &emit_branch) {
        return emit_blocks(node, types, emit_branch, true);
    }

    void conditional_expression_emitter::emit_branches(const ast_node &node, const std::function<void(const ast_node &)> &emit_branch) {
        const auto emit_without_value = [&emit_branch](const ast_node &branch) {
            emit_branch(branch);

            return std::vector<register_number>{};
        };

        emit_blocks(node, {}, emit_without_value, true);
    }
} // shade
