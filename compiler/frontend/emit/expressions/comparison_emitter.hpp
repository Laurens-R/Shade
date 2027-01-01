//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_COMPARISON_EMITTER_HPP
#define SHADE_COMPARISON_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

#include "../../lang/ops_and_actions.hpp"

namespace shade {
    class function_context;
    struct ast_node;

    /// Emits `==` `!=` `<` `>` `<=` `>=`. See /docs/compiler/code-generation/translation.md#expressions.
    class comparison_emitter {
        private:
            function_context &p_context;

            register_number compare_floating_point(ops_and_actions operation, register_number left, register_number right);
            //a comparison of two SIMD values gives a mask
            register_number compare_simd_integers(ops_and_actions operation, register_number left, register_number right, bool is_signed);
            register_number compare_simd_floating_point(ops_and_actions operation, register_number left, register_number right);

        public:
            explicit comparison_emitter(function_context &context);

            register_number emit(const ast_node &node);

            /// The result of a comparison of two integers or addresses.
            register_number compare_integers(ops_and_actions operation, register_number left, register_number right, bool is_signed);
    };
} // shade

#endif //SHADE_COMPARISON_EMITTER_HPP
