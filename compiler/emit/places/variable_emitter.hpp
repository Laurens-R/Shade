//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_VARIABLE_EMITTER_HPP
#define SHADE_VARIABLE_EMITTER_HPP

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    class function_context;
    struct ast_node;
    struct variable_definition;

    /// Emits the address where a variable is stored, or a field that is used by its name in a method.
    class variable_emitter {
        private:
            function_context &p_context;

            /// A function can use the variable before its declaration has run.
            void check_has_value(const ast_node &node, const variable_definition &variable);

        public:
            explicit variable_emitter(function_context &context);

            /// The address of the variable itself, also if it is a reference.
            register_number emit(const ast_node &node);

            /// The same for the declaration of the variable, which has no value yet.
            register_number emit_declared(const ast_node &node);
    };
} // shade

#endif //SHADE_VARIABLE_EMITTER_HPP
