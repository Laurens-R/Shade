//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_FUNCTION_CALL_EMITTER_HPP
#define SHADE_FUNCTION_CALL_EMITTER_HPP

#include "../emitted_value.hpp"

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits a call to a function in the source. See /docs/compiler/code-generation/translation.md#calls.
    class function_call_emitter {
        private:
            function_context &p_context;

        public:
            explicit function_call_emitter(function_context &context);

            emitted_value emit(const ast_node &node);
    };
} // shade

#endif //SHADE_FUNCTION_CALL_EMITTER_HPP
