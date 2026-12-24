//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_HOST_FUNCTION_LIST_HPP
#define SHADE_HOST_FUNCTION_LIST_HPP

#include <string>
#include <string_view>
#include <vector>

#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/function_declaration.hpp>

#include "../load_error.hpp"
#include "host_function.hpp"
#include "host_type_list.hpp"

namespace shade {
    /// Everything that the host has registered, and the comparison with a program. See /docs/runtime/external-functions.md#comparing-with-the-program.
    class host_function_list {
        private:
            std::vector<host_function> p_functions;

            /// Says which declaration the program needs, and which ones the host has with the same path.
            [[nodiscard]] std::string describe_missing_function(const function_declaration &declaration) const;

            /// Whether a function with this path uses a type that is not registered. Its other differences are then not certain.
            [[nodiscard]] bool has_incomplete_function(std::string_view path) const;

        public:
            /// Throws a `std::logic_error` if the host has registered the same function before.
            void add(host_function function, const host_type_list &types);

            /// Fills in the texts of the types. Returns an error for each type that is not registered.
            [[nodiscard]] std::vector<load_error> complete(const host_type_list &types);

            /// The function for the declaration in the program. Returns nullptr if there is none.
            [[nodiscard]] const host_function *find(const function_declaration &declaration) const;

            /// Returns all differences with the program.
            [[nodiscard]] std::vector<load_error> find_errors(const bytecode_program &program, const host_type_list &types) const;
    };
} // shade

#endif //SHADE_HOST_FUNCTION_LIST_HPP
