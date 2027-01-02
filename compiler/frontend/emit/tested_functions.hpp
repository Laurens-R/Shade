//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#ifndef SHADE_TESTED_FUNCTIONS_HPP
#define SHADE_TESTED_FUNCTIONS_HPP

#include <filesystem>
#include <string_view>
#include <vector>

#include <shared/bytecode/test_description.hpp>

namespace shade {
    struct compile_options;
    class definition_numbers;
    struct function_definition;
    class source_table;

    /// Which functions have a special place in the bytecode because of tests. See /docs/runtime/testing.md#a-test-build.
    class tested_functions {
        private:
            /// The file of `std::testing` in the lib folder.
            static constexpr std::string_view p_checks_file = "std/testing.shade";

            const source_table &p_sources;
            const definition_numbers &p_numbers;
            bool p_is_test_build;
            /// The real path of the file with the checks. Empty if there is no lib folder.
            std::filesystem::path p_checks_path;

            /// Whether the function is a test that the program can run.
            [[nodiscard]] bool is_kept_test(const function_definition &function) const;

        public:
            explicit tested_functions(const source_table &sources, const definition_numbers &numbers, const compile_options &options);

            /// Whether the function is a test, or a lambda in one, that is not in the bytecode.
            [[nodiscard]] bool is_left_out(const function_definition &function) const;

            /// Whether the function checks a value, so that a failure has the line of its call. See /docs/runtime/testing.md#position-of-a-check.
            [[nodiscard]] bool is_check(const function_definition &function) const;

            /// The tests among these functions, in the order of the source. The functions must have a number.
            [[nodiscard]] std::vector<test_description> create_list(std::vector<const function_definition *> functions) const;
    };
} // shade

#endif //SHADE_TESTED_FUNCTIONS_HPP
