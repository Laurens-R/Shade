//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_LOOP_EXIT_EMITTER_HPP
#define SHADE_LOOP_EXIT_EMITTER_HPP

namespace shade {
    class function_context;
    struct loop_blocks;

    /// Emits `break` and `continue`, for the innermost loop. See /docs/compiler/code-generation/translation.md#loops.
    class loop_exit_emitter {
        private:
            function_context &p_context;

            /// Throws outside a loop. The reference is only valid until another loop is added.
            loop_blocks &get_loop();

        public:
            explicit loop_exit_emitter(function_context &context);

            void emit_break();
            void emit_continue();
    };
} // shade

#endif //SHADE_LOOP_EXIT_EMITTER_HPP
