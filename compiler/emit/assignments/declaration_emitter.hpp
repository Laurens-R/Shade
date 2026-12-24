//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_DECLARATION_EMITTER_HPP
#define SHADE_DECLARATION_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;
    struct type_expression;
    struct variable_definition;

    /// Emits the declaration of a variable, with its initial value or its zero value. See /docs/compiler/code-generation/translation.md#variables.
    class declaration_emitter {
        private:
            function_context &p_context;

            /// Whether a function can use the variable before its declaration.
            [[nodiscard]] bool is_visible(const variable_definition *module_variable) const;

            /// If a function can have used the variable, its initial value can still depend on the old one.
            void emit_value(const ast_node &assignment, const type_expression &type, register_number address, bool has_old_value);

        public:
            explicit declaration_emitter(function_context &context);

            void emit(const ast_node &node);
    };
} // shade

#endif //SHADE_DECLARATION_EMITTER_HPP
