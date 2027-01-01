//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_C_TYPE_TRANSLATOR_HPP
#define SHADE_C_TYPE_TRANSLATOR_HPP

#include <optional>

#include <shared/bytecode/c_type.hpp>
#include <shared/bytecode/c_value_type.hpp>

namespace shade {
    struct type_expression;

    /// Tells what C receives for a type of Shade. See /docs/compiler/code-generation/external-functions.md#structs-and-addresses.
    class c_type_translator {
        private:
            /// Adds the types of all values inside the type. Returns false if they are not floating-point numbers of the same type.
            static bool add_values(const type_expression &type, std::optional<c_type> &found);

        public:
            /// Throws a `compiler_exception` for a type that is not supported yet.
            static c_value_type get_type(const type_expression &written_type);
    };
} // shade

#endif //SHADE_C_TYPE_TRANSLATOR_HPP
