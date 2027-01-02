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
#include "function_type_description.hpp"
#include "simd_data.hpp"
#include "struct_description.hpp"
#include "test_description.hpp"

namespace shade {
    struct module_variable {
        std::string path;
        size_t size = 0;
        size_t alignment = 1;

        bool operator==(const module_variable &) const = default;
    };

    /// A complete program. It does not refer to the source or to anything else of the compiler. See /docs/compiler/code-generation/bytecode.md#parts-of-a-program.
    struct bytecode_program {
        std::vector<bytecode_function> functions;
        /// The function with the module-level statements.
        std::optional<function_number> start_function;
        /// The function that releases the variables of modules, if there is anything to release.
        std::optional<function_number> end_function;
        std::vector<module_variable> module_variables;
        /// The texts of string literals, which must be valid UTF-8. The numbers in front of each one and the null character after it are added when the program is loaded.
        std::vector<std::string> constant_data;
        std::vector<external_function> external_functions;
        /// Everything that the host can find by its path.
        std::vector<callable_function> callable_functions;
        /// The tests of the main file, in the order of the source. Only in a test build.
        std::vector<test_description> tests;
        /// The types that the host can use as well.
        std::vector<struct_description> structs;
        std::vector<enum_description> enums;
        /// The function types that the host can use, each one once.
        std::vector<function_type_description> function_types;
        /// The functions that release an object and a value of any type. Only if they are used, or if a struct of the list must be released.
        std::optional<function_number> release_object_function;
        std::optional<function_number> release_value_function;
        /// The function that releases what an `owned ref func` owns. Only if it is used.
        std::optional<function_number> release_function_value_function;
        /// The step function of every function value that the host makes. Only if there are function types.
        std::optional<function_number> release_host_value_function;
        /// The functions that add 1 to the count of a text, and that subtract 1 and release it. Only if they are used.
        std::optional<function_number> share_text_function;
        std::optional<function_number> release_text_function;
        /// The signatures of the calls to an address.
        std::vector<function_signature> signatures;
        /// The constants and positions of the SIMD instructions.
        simd_data simd_rows;
        /// The names of the source files, for the positions.
        std::vector<std::string> files;
        /// Whether the runtime must do the checks that only a debug build has.
        bool is_debug_build = false;
        /// Whether the program is made to run its tests. See /docs/runtime/testing.md#a-test-build.
        bool is_test_build = false;

        bool operator==(const bytecode_program &) const = default;
    };
} // shade

#endif //SHADE_BYTECODE_PROGRAM_HPP
