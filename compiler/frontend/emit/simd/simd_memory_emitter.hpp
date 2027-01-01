//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_SIMD_MEMORY_EMITTER_HPP
#define SHADE_SIMD_MEMORY_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits `simd_load` and `simd_store`. See /docs/compiler/code-generation/simd.md#from-the-ast-to-bytecode.
    class simd_memory_emitter {
        private:
            function_context &p_context;

            /// The address of the first element, after checking that all of them exist.
            register_number emit_address(const ast_node &call, bytecode_type type);

        public:
            explicit simd_memory_emitter(function_context &context);

            register_number emit_load(const ast_node &call);
            void emit_store(const ast_node &call);
    };
} // shade

#endif //SHADE_SIMD_MEMORY_EMITTER_HPP
