//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_HOST_VALUE_EMITTER_HPP
#define SHADE_HOST_VALUE_EMITTER_HPP

#include <string>
#include <unordered_set>

#include <shared/bytecode/bytecode_program.hpp>

#include "program_context.hpp"

namespace shade {
    struct function_definition;
    struct type_expression;
    class program_structure;

    /// Makes the functions for the function values that the host makes: one that calls such a value for each function type that the host can use, and one that releases all of them. See /docs/compiler/code-generation/functions-as-values.md#values-that-the-host-makes.
    class host_value_emitter {
        private:
            bytecode_program &p_program;
            const program_context &p_context;
            /// The function types that have their function already.
            std::unordered_set<std::string> p_names;

            host_value_emitter(bytecode_program &program, const program_context &context);

            /// Adds the function type itself, or that of the elements of an array, and the function types in it.
            void add_type(const type_expression &type);
            void add_types(const function_definition &function);

            void emit_call_function(const type_expression &type, const std::string &name);
            void emit_release_function();

        public:
            /// The program must have the list of structs. Does nothing if the host cannot use any function type.
            static void emit(program_structure &structure, bytecode_program &program, const program_context &context);
    };
} // shade

#endif //SHADE_HOST_VALUE_EMITTER_HPP
