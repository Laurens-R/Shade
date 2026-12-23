//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_VALUE_ASSIGNMENT_EMITTER_HPP
#define SHADE_VALUE_ASSIGNMENT_EMITTER_HPP

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits an assignment with `=`. See /docs/compiler/code-generation/translation.md#assignments.
    class value_assignment_emitter {
        private:
            function_context &p_context;

        public:
            explicit value_assignment_emitter(function_context &context);

            void emit(const ast_node &node);
    };
} // shade

#endif //SHADE_VALUE_ASSIGNMENT_EMITTER_HPP
