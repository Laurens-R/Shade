//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_COMPOUND_ASSIGNMENT_EMITTER_HPP
#define SHADE_COMPOUND_ASSIGNMENT_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits an assignment with a compound operator, such as `+=`. See /docs/compiler/code-generation/translation.md#assignments.
    class compound_assignment_emitter {
        private:
            function_context &p_context;

            /// The left operand must have the type of the calculation.
            register_number calculate(const ast_node &node, register_number left, register_number right);

        public:
            explicit compound_assignment_emitter(function_context &context);

            void emit(const ast_node &node);
    };
} // shade

#endif //SHADE_COMPOUND_ASSIGNMENT_EMITTER_HPP
