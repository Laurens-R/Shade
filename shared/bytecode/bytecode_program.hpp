//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_BYTECODE_PROGRAM_HPP
#define SHADE_BYTECODE_PROGRAM_HPP

#include <cstddef>
#include <optional>
#include <string>
#include <vector>

#include "bytecode_function.hpp"
#include "bytecode_number.hpp"
#include "callable_function.hpp"
#include "enum_description.hpp"
#include "external_function.hpp"
#include "function_signature.hpp"
#include "struct_description.hpp"

namespace shade {
    struct module_variable {
        std::string path;
        size_t size = 0;
        size_t alignment = 1;
    };

    /// A complete program. It does not refer to the source or to anything else of the compiler. See /docs/compiler/code-generation/bytecode.md#parts-of-a-program.
    struct bytecode_program {
        std::vector<bytecode_function> functions;
        /// The function with the module-level statements.
        std::optional<function_number> start_function;
        /// The function that releases the variables of modules, if there is anything to release.
        std::optional<function_number> end_function;
        std::vector<module_variable> module_variables;
        /// The texts of string literals. The null character after each one is not a part of it.
        std::vector<std::string> constant_data;
        std::vector<external_function> external_functions;
        /// Everything that the host can find by its path.
        std::vector<callable_function> callable_functions;
        /// The types that the host can use as well.
        std::vector<struct_description> structs;
        std::vector<enum_description> enums;
        /// The functions that release an object and a value of any type. Only if they are used, or if a struct of the list must be released.
        std::optional<function_number> release_object_function;
        std::optional<function_number> release_value_function;
        /// The signatures of the calls to an address.
        std::vector<function_signature> signatures;
        /// The names of the source files, for the positions.
        std::vector<std::string> files;
        /// Whether the runtime must do the checks that only a debug build has.
        bool is_debug_build = false;
    };
} // shade

#endif //SHADE_BYTECODE_PROGRAM_HPP
