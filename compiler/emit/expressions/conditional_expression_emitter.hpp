//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_CONDITIONAL_EXPRESSION_EMITTER_HPP
#define SHADE_CONDITIONAL_EXPRESSION_EMITTER_HPP

#include "../emitted_value.hpp"

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits `? :`, of which both branches have a value. See /docs/compiler/code-generation/translation.md#expressions.
    class conditional_expression_emitter {
        private:
            function_context &p_context;

        public:
            explicit conditional_expression_emitter(function_context &context);

            emitted_value emit(const ast_node &node);
    };
} // shade

#endif //SHADE_CONDITIONAL_EXPRESSION_EMITTER_HPP
