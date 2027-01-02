//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "tested_functions.hpp"

#include <algorithm>

#include <shared/bytecode/bytecode_number.hpp>

#include "../compile_options.hpp"
#include "../meta/function_definition.hpp"
#include "../source/source_finder.hpp"
#include "../source/source_table.hpp"
#include "definition_numbers.hpp"

namespace shade {
    tested_functions::tested_functions(const source_table &sources, const definition_numbers &numbers, const compile_options &options) : p_sources(sources), p_numbers(numbers), p_is_test_build(options.is_test_build) {
        if (!options.import_folder.empty()) {
            p_checks_path = source_finder::get_real_path(options.import_folder / p_checks_file);
        }
    }

    bool tested_functions::is_kept_test(const function_definition &function) const {
        return p_is_test_build && function.is_test() && p_sources.get_file(function.name_position) == file_number{0};
    }

    bool tested_functions::is_left_out(const function_definition &function) const {
        const auto &source_function = function.get_source_function();

        return source_function.is_test() && !is_kept_test(source_function);
    }

    bool tested_functions::is_check(const function_definition &function) const {
        //a program can open the module `std::testing` again, so only the file tells which functions are checks
        return !p_checks_path.empty() && !function.is_private && !function.is_method && !function.get_generated_origin() && p_sources.get_path(function.name_position) == p_checks_path;
    }

    std::vector<test_description> tested_functions::create_list(std::vector<const function_definition *> functions) const {
        std::erase_if(functions, [this](const function_definition *const function) { return !is_kept_test(*function); });
        std::ranges::sort(functions, {}, &function_definition::name_position);
        std::vector<test_description> tests;

        for (const auto *const function : functions) {
            const auto &position = function->name_position;
            tests.push_back({.path = function->full_path.to_std_string(), .function = p_numbers.get_function(*function), .position = {.file = p_sources.get_file(position), .line = position.line}});
        }

        return tests;
    }
} // shade
