//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_REFERENCE_ASSIGNMENT_EMITTER_HPP
#define SHADE_REFERENCE_ASSIGNMENT_EMITTER_HPP

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits `:=`, which gives a reference another address.
    class reference_assignment_emitter {
        private:
            function_context &p_context;

        public:
            explicit reference_assignment_emitter(function_context &context);

            void emit(const ast_node &node);
    };
} // shade

#endif //SHADE_REFERENCE_ASSIGNMENT_EMITTER_HPP
