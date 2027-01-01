//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_SIMD_LIST_EMITTER_HPP
#define SHADE_SIMD_LIST_EMITTER_HPP

#include <optional>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits a SIMD value from a list with a number for each element, or from one number for all of them. See /docs/compiler/code-generation/simd.md#from-the-ast-to-bytecode.
    class simd_list_emitter {
        private:
            function_context &p_context;

        public:
            explicit simd_list_emitter(function_context &context);

            register_number emit(const ast_node &list);

            /// The value with this number for every element, if the compiler knows the number. It must have the type of the elements.
            std::optional<register_number> emit_repeated_constant(const ast_node &number, bytecode_type type);
    };
} // shade

#endif //SHADE_SIMD_LIST_EMITTER_HPP
