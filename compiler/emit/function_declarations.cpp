//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "function_declarations.hpp"

#include "../meta/function_definition.hpp"
#include "../meta/module_definition.hpp"
#include "../meta/type_expression.hpp"

namespace shade {
    function_declaration function_declarations::create(const function_definition &function) {
        function_declaration declaration{.path = function.full_path.to_std_string()};

        for (const auto &argument : function.arguments) {
            auto type = argument.type;

            //the caller does not notice whether the function can change its own copy
            if (!type.is_ref && !type.is_ptr() && !type.has_dynamic_array_part() && !type.has_address_elements() && !type.is_function()) {
                type.is_const = false;
            }

            declaration.parameter_types.push_back(type.get_name().to_std_string());
        }

        if (function.has_return_type) {
            declaration.return_type = function.return_type.get_name().to_std_string();
        }

        return declaration;
    }

    bool function_declarations::is_callable_by_host(const function_definition &function) {
        if (function.is_private || function.is_method || function.is_generic() || function.get_generated_origin()) {
            return false;
        }

        for (const auto *module = function.related_module; module != nullptr; module = module->get_parent_module()) {
            if (module->is_private) {
                return false;
            }
        }

        return true;
    }
} // shade
