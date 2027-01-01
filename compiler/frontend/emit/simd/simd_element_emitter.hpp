//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_SIMD_ELEMENT_EMITTER_HPP
#define SHADE_SIMD_ELEMENT_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits `v[i]` as a value. It never uses the address of `v` itself, so that a variable can stay in a register. See /docs/compiler/code-generation/simd.md#from-the-ast-to-bytecode.
    class simd_element_emitter {
        private:
            function_context &p_context;

        public:
            explicit simd_element_emitter(function_context &context);

            register_number emit(const ast_node &node);
    };
} // shade

#endif //SHADE_SIMD_ELEMENT_EMITTER_HPP
