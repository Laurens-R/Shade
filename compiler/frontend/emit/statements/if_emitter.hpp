//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_IF_EMITTER_HPP
#define SHADE_IF_EMITTER_HPP

#include <optional>
#include <span>

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits an `if` with everything that belongs to it. See /docs/compiler/code-generation/translation.md#if.
    class if_emitter {
        private:
            function_context &p_context;

            /// Gives the common end, and adds it first if nothing went there before.
            block_number get_end(std::optional<block_number> &end);

            /// Emits the statements of one part, and continues with the common end if they reach their own end.
            void emit_part(const ast_node &part, std::optional<block_number> &end);

        public:
            explicit if_emitter(function_context &context);

            /// The parts of one `if`: the `conditional`, each `conditional_else_if`, and possibly a `conditional_else`.
            void emit(std::span<const ast_node *const> parts);
    };
} // shade

#endif //SHADE_IF_EMITTER_HPP
