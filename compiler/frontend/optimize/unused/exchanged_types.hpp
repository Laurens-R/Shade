//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#ifndef SHADE_EXCHANGED_TYPES_HPP
#define SHADE_EXCHANGED_TYPES_HPP

#include <cstddef>
#include <string_view>
#include <unordered_map>

#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/constructor_description.hpp>
#include <shared/bytecode/function_declaration.hpp>

#include "needed_parts.hpp"

namespace shade {
    /// Finds the types that the program can still exchange with the host, and keeps what the host needs to release them or to pass them on. See /docs/compiler/optimizer.md#types-that-are-exchanged.
    class exchanged_types {
        private:
            struct struct_constructor {
                size_t struct_index = 0;
                const constructor_description *description = nullptr;
            };

            const bytecode_program &p_program;
            needed_parts &p_parts;
            /// The places in the lists of the program. A declaration only has the names.
            std::unordered_map<std::string_view, size_t> p_structs;
            std::unordered_map<std::string_view, size_t> p_function_types;
            std::unordered_map<function_number, const function_declaration *> p_callable_functions;
            std::unordered_map<function_number, struct_constructor> p_constructors;

            /// Adds the struct or function type that the type contains, if there is one.
            void add_type(std::string_view type);
            void add_parameters(const constructor_description &constructor);

        public:
            /// Both must exist as long as this object.
            exchanged_types(const bytecode_program &program, needed_parts &parts);

            void add_declaration(const function_declaration &declaration);

            /// A needed function: the host can still find it, or use it to create a value.
            void visit_function(function_number function);
            void visit_struct(size_t index);
            void visit_function_type(size_t index);
    };
} // shade

#endif //SHADE_EXCHANGED_TYPES_HPP
