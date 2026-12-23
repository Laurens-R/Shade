//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_STATEMENT_EMITTER_HPP
#define SHADE_STATEMENT_EMITTER_HPP

#include <span>

namespace shade {
    class function_context;
    struct ast_node;

    /// Chooses the class for a statement. See /docs/compiler/code-generation/translation.md#statements.
    class statement_emitter {
        private:
            function_context &p_context;

        public:
            explicit statement_emitter(function_context &context);

            /// Emits one statement. Not for an `if`, because the statements after it can belong to it.
            void emit(const ast_node &node);

            /// Emits the statements of a block, up to the first one that can never run.
            void emit_all(std::span<const ast_node *const> statements);

            /// Emits the statements in a loop, block or part of an `if`.
            void emit_body(const ast_node &node);
    };
} // shade

#endif //SHADE_STATEMENT_EMITTER_HPP
