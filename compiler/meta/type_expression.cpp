//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include "type_expression.hpp"

#include <algorithm>
#include <iterator>
#include <ranges>
#include <string>
#include <string_view>

#include "../compiler_exception.hpp"
#include "../lang/spelling.hpp"

#include "function_type.hpp"
#include "type_checker.hpp"
#include "type_definition.hpp"
#include "variable_definition.hpp"

namespace shade {
    /// The size of an array in which every element has the given size.
    static size_t get_array_size(const array_part &part, const size_t element_size) {
        return part.is_dynamic ? address_with_length_size : multiply_size(element_size, part.size);
    }

    type_expression type_expression::create_unknown(const size_t token_index_from, const size_t token_index_to) {
        type_expression type;
        type.token_index_from = token_index_from;
        type.token_index_to = token_index_to;
        type.is_valid = false;

        return type;
    }

    std::string type_expression::get_names(const std::vector<type_expression> &types) {
        std::string names;

        for (const auto &type : types) {
            names += (names.empty() ? "" : ", ") + type.get_name().to_std_string();
        }

        return names;
    }

    cstring type_expression::get_name() const {
        if (is_void()) {
            return cstring::empty();
        }

        if (is_raw_address()) {
            return spelling::types::keyword_pointer;
        }

        std::string name;
        const auto add_modifier = [&name](const bool is_present, const std::string_view modifier) {
            if (is_present) {
                name += std::string(modifier) + " ";
            }
        };
        add_modifier(is_owned, spelling::types::keyword_owning);
        add_modifier(is_const, spelling::types::keyword_constant);
        add_modifier(is_ref, spelling::types::keyword_reference);
        add_modifier(is_ptr, spelling::types::keyword_pointer);

        if (is_function()) {
            name += "func(" + get_names(function->parameter_types) + ")";

            if (!function->return_type.is_void()) {
                name += " -> " + function->return_type.get_name().to_std_string();
            }
        } else {
            name += type->full_path.to_c_string();
        }

        if (!generic_arguments.empty()) {
            name += "<" + get_names(generic_arguments) + ">";
        }

        for (const auto &part : array_parts) {
            name += part.get_name().to_std_string();
        }

        return cstring(name.c_str());
    }

    type_expression type_expression::get_underlying_type() const {
        type_expression underlying_type = *this;
        underlying_type.is_owned = false;
        underlying_type.is_const = false;
        underlying_type.is_ref = is_function();
        underlying_type.is_ptr = false;

        return underlying_type;
    }

    bool type_expression::has_generic_parameter() const {
        if (is_function()) {
            return function->return_type.has_generic_parameter() || std::ranges::any_of(function->parameter_types, &type_expression::has_generic_parameter);
        }
        const auto is_calculation = [](const array_part &part) { return part.calculation != nullptr; };

        return (type != nullptr && type->is_generic_parameter()) || std::ranges::any_of(generic_arguments, &type_expression::has_generic_parameter) || std::ranges::any_of(array_parts, is_calculation);
    }

    const std::vector<type_expression> &type_expression::get_generic_arguments() const {
        return type != nullptr && type->generic_type != nullptr ? type->generic_arguments : generic_arguments;
    }

    std::expected<type_expression, type_error> type_expression::fill_in_generics(const std::vector<cstring> &parameter_names, const std::vector<type_expression> &arguments) const {
        if (arguments.size() != parameter_names.size()) {
            return std::unexpected(type_error{type_error_reason::generic_argument_unknown});
        }

        type_expression result = *this;

        for (auto &part : result.array_parts) {
            const auto filled_in_part = part.fill_in_generics(parameter_names, arguments);

            if (!filled_in_part) {
                return std::unexpected(filled_in_part.error());
            }

            part = *filled_in_part;
        }

        if (type != nullptr && type->is_generic_parameter()) {
            const auto found_parameter = std::ranges::find(parameter_names, type->name);

            if (found_parameter == parameter_names.end()) {
                //it belongs to the surrounding struct or function
                return result;
            }

            return type_checker::combine_modifiers(result, arguments.at(std::ranges::distance(parameter_names.begin(), found_parameter)));
        }

        type_error error = {type_error_reason::generic_argument_unknown};
        const auto fill_in = [&parameter_names, &arguments, &error](type_expression &part) {
            const auto filled_in_part = part.fill_in_generics(parameter_names, arguments);

            if (filled_in_part) {
                part = *filled_in_part;
            } else {
                error = filled_in_part.error();
            }

            return filled_in_part.has_value();
        };

        if (!std::ranges::all_of(result.generic_arguments, fill_in)) {
            return std::unexpected(error);
        }

        if (is_function()) {
            function_type filled_in_function = *function;

            if (!std::ranges::all_of(filled_in_function.parameter_types, fill_in) || !fill_in(filled_in_function.return_type)) {
                return std::unexpected(error);
            }

            result.function = std::make_shared<const function_type>(filled_in_function);
        }

        return result;
    }

    void type_expression::replace_with(const std::expected<type_expression, type_error> &filled_in_type) {
        if (filled_in_type) {
            *this = *filled_in_type;
        } else {
            is_valid = false;
        }
    }

    type_expression type_expression::get_element_type() const {
        if (array_parts.empty()) {
            throw compiler_exception("get_element_type: the type is not an array.");
        }

        type_expression element_type = *this;
        element_type.array_parts.erase(element_type.array_parts.begin());

        //these belong to the array as a whole
        element_type.is_owned = false;
        element_type.is_ref = false;
        element_type.is_ptr = false;

        return element_type;
    }

    bool type_expression::has_dynamic_array_part() const {
        return std::ranges::any_of(array_parts, &array_part::is_dynamic);
    }

    bool type_expression::contains_by_value(const type_definition &other) const {
        return !is_void() && !is_stored_by_address() && type->contains_by_value(other);
    }

    bool type_expression::has_valid_array_size() const {
        if (is_void()) {
            throw compiler_exception("has_valid_array_size: the type expression has no type.");
        }

        size_t size = is_function() ? address_with_length_size : type->get_size();

        if (size >= largest_size) {
            return true;
        }

        //the last part is the innermost array
        return std::ranges::all_of(array_parts | std::views::reverse, [&size](const array_part &part) {
            size = get_array_size(part, size);
            return size < largest_size;
        });
    }

    size_t type_expression::get_size() const {
        if (is_void() && !is_valid) {
            return 0;
        }

        if (is_void()) {
            throw compiler_exception("get_size: the type expression has no type.");
        }

        if (is_ptr) {
            return address_size;
        }

        if (is_ref || is_function()) {
            return address_with_length_size;
        }

        //the size of the type is only needed if its values are stored in place. Otherwise a struct that refers to itself would never end.
        size_t size = has_dynamic_array_part() ? 0 : type->get_size();

        for (const auto &part : array_parts | std::views::reverse) {
            size = get_array_size(part, size);
        }

        return size;
    }

    bool type_expression::has_valid_size() const {
        if (is_stored_by_address()) {
            return true;
        }

        const bool are_fields_valid = is_valid && std::ranges::all_of(type->fields, [](const variable_definition &field) { return field.type_declaration.has_valid_size(); });

        return are_fields_valid && get_size() < largest_size;
    }

    size_t type_expression::get_alignment() const {
        if (is_void() && !is_valid) {
            return 1;
        }

        if (is_void()) {
            throw compiler_exception("get_alignment: the type expression has no type.");
        }

        return is_stored_by_address() ? address_size : type->get_alignment();
    }
} // shade
