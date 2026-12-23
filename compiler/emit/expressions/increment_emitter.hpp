//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_INCREMENT_EMITTER_HPP
#define SHADE_INCREMENT_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits `++` and `--`, before or after their operand. See /docs/compiler/code-generation/translation.md#expressions.
    class increment_emitter {
        private:
            function_context &p_context;

        public:
            explicit increment_emitter(function_context &context);

            register_number emit(const ast_node &node);
    };
} // shade

#endif //SHADE_INCREMENT_EMITTER_HPP
