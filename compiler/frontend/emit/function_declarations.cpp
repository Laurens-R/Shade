//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "function_declarations.hpp"

#include <algorithm>
#include <memory>
#include <utility>

#include "../meta/function_definition.hpp"
#include "../meta/function_type.hpp"
#include "../meta/module_definition.hpp"
#include "../meta/type_checker.hpp"
#include "../meta/type_expression.hpp"

namespace shade {
    void function_declarations::remove_unnoticed_constants(type_expression &type, const bool is_passed) {
        //the host gets the elements of an alias of an array
        type = type_checker::get_exchanged_type(type);

        if (type.function != nullptr) {
            auto function = *type.function;

            for (auto &parameter : function.parameter_types) {
                remove_unnoticed_constants(parameter, true);
            }

            remove_unnoticed_constants(function.return_type, true);
            type.function = std::make_shared<const function_type>(std::move(function));
        }

        const bool is_copy = type.is_function() || !(type.is_ref || type.is_ptr() || type.has_dynamic_array_part() || type.has_address_elements());

        if (is_passed && is_copy) {
            type.is_const = false;
        }
    }

    std::string function_declarations::get_type_name(type_expression type, const bool is_passed) {
        remove_unnoticed_constants(type, is_passed);

        return type.get_name().to_std_string();
    }

    std::string function_declarations::get_function_type_name(const type_expression &type) {
        return get_type_name({.function = type.function}, false);
    }

    function_declaration function_declarations::create(const function_definition &function) {
        function_declaration declaration{.path = function.full_path.to_std_string()};

        for (const auto &argument : function.arguments) {
            declaration.parameter_types.push_back(get_type_name(argument.type, true));
        }

        if (function.has_return_type) {
            declaration.return_type = get_type_name(function.return_type, true);
        }

        return declaration;
    }

    bool function_declarations::has_types_of_host(const function_definition &function) {
        return !type_checker::contains_simd(function.return_type) && std::ranges::none_of(function.arguments, type_checker::contains_simd, &function_argument::type);
    }

    bool function_declarations::is_callable_by_host(const function_definition &function) {
        if (function.is_private || function.is_method || function.is_generic() || function.is_test() || function.get_generated_origin() || !has_types_of_host(function)) {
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
