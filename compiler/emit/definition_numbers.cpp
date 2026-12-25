//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "definition_numbers.hpp"

#include <format>

#include "../compiler_exception.hpp"
#include "../meta/function_definition.hpp"
#include "../meta/variable_definition.hpp"

namespace shade {
    void definition_numbers::add_function(const function_definition &function, const function_number number) {
        p_functions.emplace(&function, number);
    }

    void definition_numbers::add_external_function(const function_definition &function, const external_function_number number) {
        p_external_functions.emplace(&function, number);
    }

    void definition_numbers::add_variable(const variable_definition &variable, const variable_number number) {
        p_variables.emplace(&variable, number);
    }

    bool definition_numbers::has_function(const function_definition &function) const {
        return p_functions.contains(&function);
    }

    function_number definition_numbers::get_function(const function_definition &function) const {
        const auto result = p_functions.find(&function);

        if (result == p_functions.end()) {
            throw compiler_exception(std::format("definition_numbers: the function `{}` is not in the bytecode.", function.full_path.to_c_string()));
        }

        return result->second;
    }

    external_function_number definition_numbers::get_external_function(const function_definition &function) const {
        const auto result = p_external_functions.find(&function);

        if (result == p_external_functions.end()) {
            throw compiler_exception(std::format("definition_numbers: the external function `{}` is not in the bytecode.", function.full_path.to_c_string()));
        }

        return result->second;
    }

    variable_number definition_numbers::get_variable(const variable_definition &variable) const {
        const auto result = p_variables.find(&variable);

        if (result == p_variables.end()) {
            throw compiler_exception(std::format("definition_numbers: the variable `{}` is not in the bytecode.", variable.name.to_c_string()));
        }

        return result->second;
    }
} // shade
