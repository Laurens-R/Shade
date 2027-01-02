//
// Created by laure on 11/09/2026.
//

#include "function_definition.hpp"

#include <algorithm>
#include <format>

#include <shared/spelling.hpp>

#include "../compiler_exception.hpp"
#include "../lang/path_utils.hpp"

#include "attribute_kind.hpp"
#include "function_type.hpp"
#include "type_definition.hpp"

namespace shade {
    function_definition function_definition::create(const cstring &full_path, const bool is_method) {
        function_definition result;

        result.full_path = full_path;
        result.name = path_utils::get_object_from_path(full_path);
        result.parent_path = path_utils::get_parent_namespace_from_path(full_path);
        result.is_method = is_method;

        return result;
    }

    type_expression function_definition::get_type() const {
        function_type type;
        type.return_type = return_type;

        for (const auto &argument : arguments) {
            type.parameter_types.push_back(argument.type);
        }

        return {.function = std::make_shared<const function_type>(type), .is_ref = true};
    }

    function_definition function_definition::monomorphize(const std::vector<type_expression> &type_arguments) const {
        if (type_arguments.empty() || type_arguments.size() != generic_parameters.size()) {
            throw compiler_exception("monomorphize: the number of arguments is not equal to the number of generic parameters of the function.");
        }

        auto instance = create_with_types([this, &type_arguments](const type_expression &type) {
            return fill_in_generics(type, type_arguments);
        });
        instance.generic_parameters.clear();
        instance.generic_arguments = type_arguments;

        //every argument is part of the name, as for a struct
        const cstring arguments_in_name(std::format("{}{}{}", spelling::generics::generic_begin, type_expression::get_names(type_arguments), spelling::generics::generic_end));
        instance.name = name + arguments_in_name;
        instance.full_path = full_path + arguments_in_name;
        instance.origin = {.name = instance.full_path, .is_function = true};

        return instance;
    }

    bool function_definition::is_generic() const {
        const auto *const surrounding_function = get_surrounding_function();

        return !generic_parameters.empty() || (related_type != nullptr && related_type->is_generic_type) || (surrounding_function != nullptr && surrounding_function->is_generic());
    }

    const std::optional<generated_origin> &function_definition::get_generated_origin() const {
        return related_type != nullptr ? related_type->generated_from : generated_from;
    }

    bool function_definition::is_lambda() const {
        const auto &origin_of_definition = get_generated_origin();

        return origin_of_definition && origin_of_definition->kind == generated_kind::lambda;
    }

    bool function_definition::is_external_function_value() const {
        return generated_from && generated_from->kind == generated_kind::external_function_value;
    }

    bool function_definition::is_implemented_in_c() const {
        return is_external && std::ranges::contains(attributes, attribute_kind::external_c, &attribute_instance::kind);
    }

    bool function_definition::is_main() const {
        return name == spelling::functions::main_function && parent_path.is_empty();
    }

    bool function_definition::is_macro() const {
        return std::ranges::contains(attributes, attribute_kind::macro, &attribute_instance::kind);
    }

    bool function_definition::has_preserve_attribute() const {
        return std::ranges::contains(attributes, attribute_kind::preserve, &attribute_instance::kind);
    }

    bool function_definition::is_test() const {
        return std::ranges::contains(attributes, attribute_kind::test, &attribute_instance::kind);
    }

    const function_definition *function_definition::get_surrounding_function() const {
        const auto &origin_of_definition = get_generated_origin();

        return origin_of_definition ? origin_of_definition->surrounding_function : nullptr;
    }

    const function_definition &function_definition::get_source_function() const {
        const auto *function = this;

        while (const auto *const surrounding_function = function->get_surrounding_function()) {
            function = surrounding_function;
        }

        return *function;
    }

    type_expression function_definition::create_this_type() const {
        type_expression type;

        if (!is_method || related_type == nullptr) {
            return type;
        }

        type.type = related_type;
        type.is_ref = true;

        for (const auto &parameter : related_type->generic_parameters) {
            type.generic_arguments.push_back({.type = parameter.get()});
        }

        return type;
    }

    std::expected<type_expression, type_error> function_definition::fill_in_generics(const type_expression &type, const std::vector<type_expression> &type_arguments) const {
        std::vector<cstring> parameter_names;

        for (const auto &parameter : generic_parameters) {
            parameter_names.push_back(parameter->name);
        }

        return type.fill_in_generics(parameter_names, type_arguments);
    }

    void function_definition::add_variable(const variable_definition &variable) {
        variable_definition::append_to(variables, variable);
    }

    variable_definition *function_definition::find_variable(const cstring &name) {
        return variable_names.find(variables, name, [](const variable_definition &variable) { return variable.is_visible; });
    }

    void function_definition::clear_variables() {
        variables.clear();
        variable_names.clear();
    }

    function_argument *function_definition::find_argument(const cstring &name) {
        for (auto &argument : arguments) {
            if (argument.name == name) {
                return &argument;
            }
        }
        return nullptr;
    }

    bool function_definition::can_be_called_without_values() const {
        return !is_signature_valid || std::ranges::all_of(arguments, [](const function_argument &argument) { return argument.default_value != nullptr; });
    }

    void function_definition::hide_variables_from(const size_t variable_index) {
        variable_definition::hide_from(variables, variable_index);
        variable_names.leave_out_from(variables, variable_index);
    }
} // shade