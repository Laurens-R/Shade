//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_STATEMENT_EMITTER_HPP
#define SHADE_STATEMENT_EMITTER_HPP

#include <span>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/code_place.hpp>

namespace shade {
    class function_context;
    struct ast_node;

    /// Chooses the class for a statement. See /docs/compiler/code-generation/translation.md#statements.
    class statement_emitter {
        private:
            function_context &p_context;

            /// An expression of which the result is not used.
            void emit_unused(const ast_node &node);

            /// A statement without other statements in it. Its temporary values are released at the end.
            void emit_single(const ast_node &node);

        public:
            explicit statement_emitter(function_context &context);

            /// Emits one statement. Not for an `if`, because the statements after it can belong to it.
            void emit(const ast_node &node);

            /// Emits the condition of an `if`, and releases its temporary values directly afterwards.
            register_number emit_condition(const ast_node &node);

            /// The same for the condition of an `else if`. The place is before the whole `if`.
            register_number emit_optional_condition(const ast_node &node, const code_place &place_before);

            /// The same for the condition of a loop, which is calculated before each pass.
            register_number emit_loop_condition(const ast_node &node);

            /// Emits the statements of a block, up to the first one that can never run. Its variables are released at the end.
            void emit_all(std::span<const ast_node *const> statements);

            /// The same for a block that is already open, and that stays open.
            void emit_in_block(std::span<const ast_node *const> statements);

            /// Emits the statements in a loop, block or part of an `if`.
            void emit_body(const ast_node &node);
    };
} // shade

#endif //SHADE_STATEMENT_EMITTER_HPP
