//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_MOVE_ASSIGNMENT_EMITTER_HPP
#define SHADE_MOVE_ASSIGNMENT_EMITTER_HPP

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits `<-` for something that exists already. See /docs/compiler/code-generation/objects-and-ownership.md#moving.
    class move_assignment_emitter {
        private:
            function_context &p_context;

        public:
            explicit move_assignment_emitter(function_context &context);

            void emit(const ast_node &node);
    };
} // shade

#endif //SHADE_MOVE_ASSIGNMENT_EMITTER_HPP
