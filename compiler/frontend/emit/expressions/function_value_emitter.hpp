//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_FUNCTION_VALUE_EMITTER_HPP
#define SHADE_FUNCTION_VALUE_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

#include "../emitted_function.hpp"

namespace shade {
    class function_context;
    struct ast_node;
    struct function_definition;

    /// Emits an expression with a function type, or `null` for one. See /docs/compiler/code-generation/functions-as-values.md#how-a-value-is-stored.
    class function_value_emitter {
        private:
            function_context &p_context;

            emitted_function emit_null();
            /// For the name of a function.
            emitted_function emit_name(const function_definition &function);
            emitted_function emit_conditional(const ast_node &node, bool has_owner);
            /// A value that has an owner, but that is not stored anywhere yet. Without an owner that takes it over, the statement releases it.
            emitted_function keep(const ast_node &node, const emitted_function &function, bool has_owner);

        public:
            explicit function_value_emitter(function_context &context);

            /// Reads the value at an address.
            emitted_function load(register_number storage);

            /// With an owner, the code around it becomes the owner of the object. That object is moved out of a variable, field or element, and a lambda gets its own memory.
            emitted_function emit(const ast_node &node, bool has_owner = false);
    };
} // shade

#endif //SHADE_FUNCTION_VALUE_EMITTER_HPP
