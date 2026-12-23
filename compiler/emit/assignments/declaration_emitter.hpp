//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_DECLARATION_EMITTER_HPP
#define SHADE_DECLARATION_EMITTER_HPP

namespace shade {
    class function_context;
    struct ast_node;

    /// Gives a variable its place, and its initial value or zero value. See /docs/compiler/code-generation/translation.md#variables.
    class declaration_emitter {
        private:
            function_context &p_context;

            /// A variable of a module has a place already, unless it is in a block.
            [[nodiscard]] static bool needs_slot(const ast_node &node);

        public:
            explicit declaration_emitter(function_context &context);

            void emit(const ast_node &node);
    };
} // shade

#endif //SHADE_DECLARATION_EMITTER_HPP
