//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_WHILE_EMITTER_HPP
#define SHADE_WHILE_EMITTER_HPP

namespace shade {
    class function_context;
    struct ast_node;

    /// See /docs/compiler/code-generation/translation.md#loops.
    class while_emitter {
        private:
            function_context &p_context;

        public:
            explicit while_emitter(function_context &context);

            void emit(const ast_node &node);
    };
} // shade

#endif //SHADE_WHILE_EMITTER_HPP
