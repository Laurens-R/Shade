//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_TEXT_COMPARISON_EMITTER_HPP
#define SHADE_TEXT_COMPARISON_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits a comparison of two strings, or of a string with `null`. See /docs/compiler/code-generation/strings.md#comparing.
    class text_comparison_emitter {
        private:
            function_context &p_context;

            /// For `==` and `!=` with a `null` in the source.
            register_number compare_with_null(const ast_node &node, const ast_node &text);

        public:
            explicit text_comparison_emitter(function_context &context);

            /// Whether an operand is a string, also through a reference, or `null`.
            static bool compares_texts(const ast_node &node);

            register_number emit(const ast_node &node);
    };
} // shade

#endif //SHADE_TEXT_COMPARISON_EMITTER_HPP
