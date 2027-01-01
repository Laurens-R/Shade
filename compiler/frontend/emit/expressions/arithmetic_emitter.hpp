//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_ARITHMETIC_EMITTER_HPP
#define SHADE_ARITHMETIC_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

#include "../../lang/ops_and_actions.hpp"

namespace shade {
    class function_context;
    struct ast_node;
    struct language_token;
    struct type_expression;

    /// Emits `+` `-` `*` `/` `%` and the unary `-` with numbers and SIMD values. See /docs/compiler/code-generation/translation.md#expressions.
    class arithmetic_emitter {
        private:
            function_context &p_context;

            register_number negate(const ast_node &node);
            register_number calculate_integers(ops_and_actions operation, register_number left, register_number right, bool is_signed);
            register_number calculate_floating_point(ops_and_actions operation, register_number left, register_number right);
            register_number calculate_simd(ops_and_actions operation, register_number left, register_number right, bool has_floating_point);

        public:
            explicit arithmetic_emitter(function_context &context);

            register_number emit(const ast_node &node);

            /// Calculates with two values of the same type. The token gives the position for an error when dividing by zero.
            register_number calculate(ops_and_actions operation, register_number left, register_number right, const type_expression &type, const language_token &token);
    };
} // shade

#endif //SHADE_ARITHMETIC_EMITTER_HPP
