//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_ASSIGNMENT_EMITTER_HPP
#define SHADE_ASSIGNMENT_EMITTER_HPP

namespace shade {
    class function_context;
    struct ast_node;

    /// Chooses the class for an assignment, by its operator. See /docs/compiler/code-generation/translation.md#assignments.
    class assignment_emitter {
        private:
            function_context &p_context;

        public:
            explicit assignment_emitter(function_context &context);

            void emit(const ast_node &node);
    };
} // shade

#endif //SHADE_ASSIGNMENT_EMITTER_HPP
