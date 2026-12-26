//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_CONDITIONAL_EXPRESSION_EMITTER_HPP
#define SHADE_CONDITIONAL_EXPRESSION_EMITTER_HPP

#include <functional>
#include <vector>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>

#include "../emitted_value.hpp"

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits `? :`, of which both branches have a value. See /docs/compiler/code-generation/translation.md#expressions.
    class conditional_expression_emitter {
        private:
            /// Emits a branch, and returns the registers with its value.
            using branch_function = std::function<std::vector<register_number>(const ast_node &)>;

            function_context &p_context;

            /// Emits the condition and a block for each branch. The block after them has the value as its parameters, which are returned. It gets its number before the blocks inside the branches, or after those of the first branch.
            std::vector<register_number> emit_blocks(const ast_node &node, const std::vector<bytecode_type> &types, const branch_function &emit_branch, bool is_end_block_first);

        public:
            explicit conditional_expression_emitter(function_context &context);

            emitted_value emit(const ast_node &node);

            /// For branches with a value in registers of these types. Returns the registers with the value of the chosen branch.
            std::vector<register_number> emit_registers(const ast_node &node, const std::vector<bytecode_type> &types, const branch_function &emit_branch);

            /// For branches that store their value themselves. Emits the condition, and calls the function for each branch in a block of its own.
            void emit_branches(const ast_node &node, const std::function<void(const ast_node &)> &emit_branch);
    };
} // shade

#endif //SHADE_CONDITIONAL_EXPRESSION_EMITTER_HPP
