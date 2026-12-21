//
// Created by Laurens Ruijtenberg on 21/12/2026.
//

#ifndef SHADE_DEFINITION_BUILDER_HPP
#define SHADE_DEFINITION_BUILDER_HPP

#include <vector>

#include <shared/utils/cstring.hpp>

#include "function_definition.hpp"
#include "generated_origin.hpp"
#include "module_definition.hpp"
#include "program_structure.hpp"
#include "type_definition.hpp"
#include "type_expression.hpp"
#include "variable_definition.hpp"

namespace shade {
    /// Creates structs and functions that are not in the source, and makes them part of the program structure.
    /// Every mistake is one of the compiler, so it throws a `compiler_exception`. See /docs/compiler/generated-definitions.md#building.
    class definition_builder {
        private:
            program_structure &p_program_structure;

        public:
            explicit definition_builder(program_structure &program);

            /// Registers a struct without contents in the module, which is that of the surrounding function. Throws if it already exists.
            type_definition &create_struct(const generated_origin &origin, const module_definition &module);

            /// Registers a function without a body in the module, which is that of the surrounding function. Throws if it already exists.
            function_definition &create_function(const generated_origin &origin, const module_definition &module, const std::vector<function_argument> &arguments, const type_expression &return_type);

            /// Registers a method without a body in a generated struct.
            function_definition &add_method(type_definition &type, const cstring &name, const std::vector<function_argument> &arguments, const type_expression &return_type);

            /// Adds a field to a generated struct. Throws if the struct is complete, or if it already has a field with the name.
            static variable_definition &add_field(type_definition &type, const cstring &name, const type_expression &field_type);

            /// Calculates the layout of a generated struct, after which no field can be added. That of a template stays unknown.
            static void complete(type_definition &type);
    };
} // shade

#endif //SHADE_DEFINITION_BUILDER_HPP
