//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_STRUCT_FUNCTION_EMITTER_HPP
#define SHADE_STRUCT_FUNCTION_EMITTER_HPP

#include <string>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/struct_description.hpp>

#include "program_context.hpp"

namespace shade {
    struct bytecode_program;
    struct type_definition;
    struct type_expression;
    class program_structure;

    /// Adds the functions with which the host creates and releases each struct. See /docs/compiler/code-generation/objects-and-ownership.md#in-the-bytecode.
    class struct_function_emitter {
        private:
            bytecode_program &p_program;
            const program_context &p_context;

            struct_function_emitter(bytecode_program &program, const program_context &context);

            /// False if the struct contains something that a later part of the compiler adds. The host has no type for that either.
            static bool is_supported(const type_expression &type);

            /// Also false if the zero value needs a constructor of an instance that the program never uses, because that one has no code.
            [[nodiscard]] bool can_emit_zero_value(const type_expression &type) const;

            /// A constructor without parameters does the same, so it is used if there is one.
            function_number get_zero_value_function(const type_expression &type);

            void add_functions(type_definition &type, struct_description &description);

        public:
            /// The name in the bytecode of the function that writes the zero value.
            static std::string get_zero_value_name(const type_definition &type);

            /// The program must have the list of structs. The step functions that this needs get their code afterwards.
            static void emit(program_structure &structure, bytecode_program &program, const program_context &context);
    };
} // shade

#endif //SHADE_STRUCT_FUNCTION_EMITTER_HPP
