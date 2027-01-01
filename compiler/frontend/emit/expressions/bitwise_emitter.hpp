//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_BITWISE_EMITTER_HPP
#define SHADE_BITWISE_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_type.hpp>

#include "../../lang/ops_and_actions.hpp"

namespace shade {
    class function_context;
    struct ast_node;
    struct type_expression;

    /// Emits `&` `|` `^` `~` and the shifts `<<` `>>`. See /docs/compiler/code-generation/translation.md#expressions.
    class bitwise_emitter {
        private:
            function_context &p_context;

            /// Gives the number of positions the type that the instruction needs: that of the value that is shifted, or an `i32` for a SIMD value. This keeps the lowest bits, which are the only ones that count.
            register_number convert_position_count(register_number count, bytecode_type target_type);

            register_number calculate_integers(ops_and_actions operation, register_number left, register_number right, bytecode_type type, bool is_signed);
            register_number calculate_simd(ops_and_actions operation, register_number left, register_number right, bool is_signed);

        public:
            explicit bitwise_emitter(function_context &context);

            register_number emit(const ast_node &node);

            /// Calculates with two values of the same type. Only the number of positions of a shift can have another integer type.
            register_number calculate(ops_and_actions operation, register_number left, register_number right, const type_expression &type);
    };
} // shade

#endif //SHADE_BITWISE_EMITTER_HPP
