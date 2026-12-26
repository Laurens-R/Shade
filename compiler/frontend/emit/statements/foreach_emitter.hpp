//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_FOREACH_EMITTER_HPP
#define SHADE_FOREACH_EMITTER_HPP

#include <functional>

#include <shared/bytecode/bytecode_number.hpp>

#include "../emitted_array.hpp"

namespace shade {
    class function_context;
    struct ast_node;
    struct emitted_text;
    struct type_expression;

    /// Emits a `foreach`. See /docs/compiler/code-generation/structs-and-references.md#foreach.
    class foreach_emitter {
        private:
            function_context &p_context;

            /// Gives the variable a copy of the element, or lets it refer to the element.
            void emit_variable(const ast_node &variable, const type_expression &element_type, register_number element);

            /// The same if the variable is an array itself.
            void emit_array_variable(const ast_node &variable, const type_expression &element_type, register_number element);

            /// The same for a `string`, or for a `const ref string` if the element is a number, `bool` or `char`. The text is already counted for the variable, and the current pass releases it.
            void emit_text_variable(const ast_node &variable, const emitted_text &text);

            /// For a loop through the characters of a string.
            void emit_text_loop(const ast_node &node);

            /// Emits what comes before the loop. The function that it returns gives the address and length for a pass.
            std::function<emitted_array()> emit_dynamic_array(const ast_node &node);

        public:
            explicit foreach_emitter(function_context &context);

            void emit(const ast_node &node);
    };
} // shade

#endif //SHADE_FOREACH_EMITTER_HPP
