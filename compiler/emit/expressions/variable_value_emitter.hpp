//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_VARIABLE_VALUE_EMITTER_HPP
#define SHADE_VARIABLE_VALUE_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits the value of a variable or constant. See /docs/compiler/code-generation/translation.md#variables.
    class variable_value_emitter {
        private:
            function_context &p_context;

        public:
            explicit variable_value_emitter(function_context &context);

            register_number emit(const ast_node &node);
    };
} // shade

#endif //SHADE_VARIABLE_VALUE_EMITTER_HPP
