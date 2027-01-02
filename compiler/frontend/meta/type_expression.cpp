//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include "type_expression.hpp"

#include <algorithm>
#include <format>
#include <iterator>
#include <ranges>
#include <string>
#include <string_view>

#include <shared/spelling.hpp>

#include "../compiler_exception.hpp"

#include "function_type.hpp"
#include "type_checker.hpp"
#include "type_definition.hpp"
#include "variable_definition.hpp"

namespace shade {
    /// The size of the innermost elements of an array, or of the type itself if it is not one. The size of a type of which the values are stored somewhere else is not needed.
    static size_t get_innermost_size(const type_expression &type) {
        if (type.has_address_elements()) {
            return type.elements.pointer_count > 0 ? address_size : address_with_length_size;
        }

        return type.has_dynamic_array_part() ? 0 : type.type->get_size();
    }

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
            if (!names.empty()) {
                names += std::format("{} ", spelling::groups::group_separator_arguments);
            }

            names += type.get_name().to_std_string_view();
        }

        return names;
    }

    /// Whether the name of the type is only its modifiers and the path of its definition.
    static bool has_simple_name(const type_expression &expression) {
        return expression.type != nullptr && expression.function == nullptr && !expression.is_array() && expression.generic_arguments.empty();
    }

    static bool has_same_definition(const type_expression &first, const type_expression &second) {
        return first.type == second.type || first.type->full_path == second.type->full_path;
    }

    bool type_expression::has_same_name(const type_expression &other) const {
        if (!has_simple_name(*this) || !has_simple_name(other)) {
            return get_name() == other.get_name();
        }

        const bool has_same_modifiers = is_owned == other.is_owned && is_const == other.is_const && is_ref == other.is_ref && pointer_count == other.pointer_count;

        return has_same_modifiers && has_same_definition(*this, other);
    }

    bool type_expression::has_underlying_type(const type_expression &other) const {
        if (!has_simple_name(*this) || !has_simple_name(other)) {
            return get_underlying_type().get_name() == other.get_name();
        }

        const bool has_modifiers = other.is_owned || other.is_const || other.is_ref || other.is_ptr();

        return !has_modifiers && has_same_definition(*this, other);
    }

    cstring type_expression::get_name() const {
        if (is_void()) {
            return cstring::empty();
        }

        if (is_raw_address()) {
            return is_const ? cstring((std::string(spelling::types::keyword_constant) + " " + std::string(spelling::types::keyword_pointer)).c_str()) : cstring(spelling::types::keyword_pointer);
        }

        std::string name;
        const auto add_modifier = [&name](const bool is_present, const std::string_view modifier) {
            if (is_present) {
                name += std::string(modifier) + " ";
            }
        };

        //only a lambda that captures it can refer to a whole fixed array
        if (is_array() && !is_dynamic_array() && is_ref) {
            auto array = *this;
            array.is_ref = false;

            return cstring(std::format("{} {}{}{}", spelling::types::keyword_reference, spelling::groups::begin_group, array.get_name().to_std_string_view(), spelling::groups::end_group));
        }

        const bool has_owned_array = std::ranges::any_of(array_parts, &array_part::is_owned);
        const bool has_borrowed_array = std::ranges::any_of(array_parts, [](const array_part &part) { return part.is_dynamic && !part.is_owned; });

        //the owner of the outer array does not own the arrays in it
        if (has_owned_array && has_borrowed_array) {
            const auto element_name = get_element_type().get_name().to_std_string();
            add_modifier(array_parts.front().is_owned, spelling::types::keyword_owning);

            return cstring(std::format("{}{}{}{}{}", name, spelling::groups::begin_group, element_name, spelling::groups::end_group, array_parts.front().get_name().to_std_string_view()));
        }

        const bool is_owner_separate = has_owned_array && has_address_elements() && !elements.is_owned;
        const bool has_return_type = function != nullptr && !function->return_type.is_void();
        const bool has_group = is_owner_separate || (is_array() && has_return_type);

        if (is_owner_separate) {
            add_modifier(true, spelling::types::keyword_owning);
            add_modifier(is_const, spelling::types::keyword_constant);
        }

        if (has_group) {
            name += spelling::groups::begin_group;
        }

        add_modifier(!is_owner_separate && (is_owned || has_owned_array || elements.is_owned), spelling::types::keyword_owning);
        add_modifier((is_const && !is_owner_separate) || elements.is_const, spelling::types::keyword_constant);
        add_modifier(is_array() ? elements.is_ref : is_ref, spelling::types::keyword_reference);

        for (size_t index = 0; index < (is_array() ? elements.pointer_count : pointer_count); ++index) {
            add_modifier(true, spelling::types::keyword_pointer);
        }

        if (function != nullptr) {
            name += std::format("{}{}{}{}", spelling::functions::keyword_func, spelling::functions::begin_arguments, get_names(function->parameter_types), spelling::functions::end_arguments);

            if (!function->return_type.is_void()) {
                name += std::format(" {} {}", spelling::functions::func_return_type, function->return_type.get_name().to_std_string_view());
            }
        } else {
            name += type->full_path.to_c_string();
        }

        if (!generic_arguments.empty()) {
            name += std::format("{}{}{}", spelling::generics::generic_begin, get_names(generic_arguments), spelling::generics::generic_end);
        }

        if (has_group) {
            name += spelling::groups::end_group;
        }

        for (const auto &part : array_parts) {
            name += part.get_name().to_std_string();
        }

        return cstring(name.c_str());
    }

    type_expression type_expression::create_array(const std::vector<array_part> &parts, const type_expression &element, const bool is_owned, const bool is_const) {
        if (parts.empty()) {
            throw compiler_exception("create_array: an array needs at least one part.");
        }

        type_expression array = element;
        array.array_parts = parts;

        for (auto &part : array.array_parts) {
            part.is_owned = part.is_dynamic && is_owned;
        }

        array.array_parts.append_range(element.array_parts);

        if (!element.is_array()) {
            array.elements = {.is_owned = element.is_owned, .is_const = element.is_const, .pointer_count = element.pointer_count, .is_ref = element.is_ref};
        }

        //the elements of an owned array can be replaced by other constant references. Every other array with constant elements is constant as a whole.
        const bool has_constant_elements = element.is_const || array.elements.is_const;
        const bool can_replace_elements = is_owned && !is_const && array.has_address_elements();
        array.is_const = is_const || (has_constant_elements && !can_replace_elements);
        array.elements.is_const = has_constant_elements && can_replace_elements;
        array.is_ref = array.is_dynamic_array();
        array.pointer_count = 0;
        array.is_owned = array.array_parts.front().is_owned;

        return array.is_dynamic_array() && !array.is_owned ? array.get_borrowed_type() : array;
    }

    bool type_expression::has_owned_contents() const {
        return is_array() && (elements.is_owned || std::ranges::any_of(array_parts | std::views::drop(1), &array_part::is_owned));
    }

    type_expression type_expression::get_borrowed_type() const {
        if (!is_array()) {
            throw compiler_exception("get_borrowed_type: the type is not an array.");
        }

        type_expression borrowed_type = *this;
        borrowed_type.is_const = is_const || elements.is_const || has_owned_contents();
        borrowed_type.is_ref = true;
        borrowed_type.pointer_count = 0;
        borrowed_type.is_owned = false;
        borrowed_type.elements.is_owned = false;
        borrowed_type.elements.is_const = false;

        if (!is_dynamic_array()) {
            borrowed_type.array_parts.front() = {.is_dynamic = true};
        }

        for (auto &part : borrowed_type.array_parts) {
            part.is_owned = false;
        }

        return borrowed_type;
    }

    type_expression type_expression::get_underlying_type() const {
        if (is_dynamic_array()) {
            return get_borrowed_type();
        }

        type_expression underlying_type = *this;
        underlying_type.is_owned = false;
        underlying_type.is_const = false;
        underlying_type.is_ref = is_function();
        underlying_type.pointer_count = 0;

        return underlying_type;
    }

    bool type_expression::has_generic_parameter() const {
        if (function != nullptr && (function->return_type.has_generic_parameter() || std::ranges::any_of(function->parameter_types, &type_expression::has_generic_parameter))) {
            return true;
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

        if (function != nullptr) {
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

        if (element_type.is_array()) {
            element_type.is_owned = element_type.array_parts.front().is_owned;
            element_type.is_ref = element_type.is_dynamic_array();
            element_type.pointer_count = 0;

            return element_type;
        }

        element_type.is_owned = elements.is_owned;
        element_type.is_const = is_const || elements.is_const;
        element_type.is_ref = elements.is_ref;
        element_type.pointer_count = elements.pointer_count;
        element_type.elements = {};

        return element_type;
    }

    bool type_expression::has_dynamic_array_part() const {
        return std::ranges::any_of(array_parts, &array_part::is_dynamic);
    }

    bool type_expression::contains_fixed_array() const {
        if (is_array()) {
            return !is_ref && !is_ptr();
        }

        return !is_void() && !is_stored_by_address() && type->contains_fixed_array();
    }

    bool type_expression::contains_string() const {
        if (is_void() || is_ref || is_ptr() || is_function()) {
            return false;
        }

        if (is_array()) {
            return get_element_type().contains_string();
        }

        return type->contains_string();
    }

    bool type_expression::contains_by_value(const type_expression &other) const {
        const auto get_name_of_value = [](type_expression type) {
            type.is_const = false;
            return type.get_name();
        };

        if (get_name_of_value(*this) == get_name_of_value(other)) {
            return true;
        }

        if (is_void() || is_ref || is_ptr() || is_function()) {
            return false;
        }

        if (is_array()) {
            return get_element_type().contains_by_value(other);
        }

        return std::ranges::any_of(type->fields, [&other](const variable_definition &field) {
            return field.type_declaration.contains_by_value(other);
        });
    }

    bool type_expression::contains_by_value(const type_definition &other) const {
        return !is_void() && !is_stored_by_address() && type->contains_by_value(other);
    }

    bool type_expression::has_valid_array_size() const {
        if (is_void()) {
            throw compiler_exception("has_valid_array_size: the type expression has no type.");
        }

        size_t size = has_address_elements() ? get_innermost_size(*this) : is_function() ? address_with_length_size : type->get_size();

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

        if (is_ptr()) {
            return address_size;
        }

        if (is_ref || is_function()) {
            return address_with_length_size;
        }

        //the size of the type is only needed if its values are stored in place. Otherwise a struct that refers to itself would never end.
        size_t size = get_innermost_size(*this);

        for (const auto &part : array_parts | std::views::reverse) {
            size = get_array_size(part, size);
        }

        return size;
    }

    bool type_expression::has_valid_size() const {
        if (is_stored_by_address()) {
            return true;
        }

        return is_valid && type->have_fields_valid_sizes() && get_size() < largest_size;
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
