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
#include "function_signature.hpp"

namespace shade {
    struct module_variable {
        std::string path;
        size_t size = 0;
        size_t alignment = 1;
    };

    enum class external_function_kind {
        host,
        c_library
    };

    struct external_function {
        external_function_kind kind = external_function_kind::host;
        std::string path;
        /// Only for a function in a C library.
        std::string library;
        /// The name in the C library. Only for a function in one.
        std::string name;
        function_signature signature;
    };

    /// A complete program. It does not refer to the source or to anything else of the compiler. See /docs/compiler/code-generation/bytecode.md#parts-of-a-program.
    struct bytecode_program {
        std::vector<bytecode_function> functions;
        /// The function with the module-level statements.
        std::optional<function_number> start_function;
        std::vector<module_variable> module_variables;
        /// The texts of string literals. The null character after each one is not a part of it.
        std::vector<std::string> constant_data;
        std::vector<external_function> external_functions;
        /// The signatures of the calls to an address.
        std::vector<function_signature> signatures;
        /// The names of the source files, for the positions.
        std::vector<std::string> files;
    };
} // shade

#endif //SHADE_BYTECODE_PROGRAM_HPP
