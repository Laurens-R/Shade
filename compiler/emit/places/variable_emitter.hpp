//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_VARIABLE_EMITTER_HPP
#define SHADE_VARIABLE_EMITTER_HPP

#include "../emitted_place.hpp"

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits the address of a variable. See /docs/compiler/code-generation/translation.md#variables.
    class variable_emitter {
        private:
            function_context &p_context;

        public:
            explicit variable_emitter(function_context &context);

            emitted_place emit(const ast_node &node);
    };
} // shade

#endif //SHADE_VARIABLE_EMITTER_HPP
