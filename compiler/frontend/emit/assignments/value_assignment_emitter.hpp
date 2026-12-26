//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_VALUE_ASSIGNMENT_EMITTER_HPP
#define SHADE_VALUE_ASSIGNMENT_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;
    struct source_position;
    struct type_expression;

    /// Emits an assignment with `=`. See /docs/compiler/code-generation/translation.md#assignments.
    class value_assignment_emitter {
        private:
            function_context &p_context;

        public:
            explicit value_assignment_emitter(function_context &context);

            /// Whether the value, or the one of a branch, does not exist yet and must be made.
            [[nodiscard]] static bool has_new_value(const ast_node &value);

            void emit(const ast_node &node);

            /// Copies a struct or fixed array that needs no release to a place that already has a value. The position is that of the operator.
            void copy_value(const ast_node &value, const type_expression &type, register_number address, const source_position &position);
    };
} // shade

#endif //SHADE_VALUE_ASSIGNMENT_EMITTER_HPP
