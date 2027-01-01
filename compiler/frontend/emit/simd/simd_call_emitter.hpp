//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_SIMD_CALL_EMITTER_HPP
#define SHADE_SIMD_CALL_EMITTER_HPP

#include <optional>

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;
    enum class simd_function;

    /// Emits the built-in functions for SIMD values, such as `simd_sum`. See /docs/compiler/code-generation/simd.md#from-the-ast-to-bytecode.
    class simd_call_emitter {
        private:
            function_context &p_context;

            /// A function with one value, of which the result has the same type, or the type of the elements.
            register_number calculate(simd_function function, register_number value, bool has_floating_point);

            /// The smallest or largest of each two elements.
            register_number choose(simd_function function, register_number left, register_number right, bool has_floating_point, bool is_signed);

        public:
            explicit simd_call_emitter(function_context &context);

            /// Without a value for `simd_store`.
            std::optional<register_number> emit(const ast_node &call);
    };
} // shade

#endif //SHADE_SIMD_CALL_EMITTER_HPP
