//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "declared_type.hpp"

#include <cstddef>

#include <shared/spelling.hpp>

namespace shade {
    bool declared_type::remove_text(std::string_view &type, const std::string_view text) {
        if (!type.starts_with(text)) {
            return false;
        }

        type.remove_prefix(text.size());

        return true;
    }

    bool declared_type::remove_modifier(std::string_view &type, const std::string_view keyword) {
        //a path can start with the same letters
        auto rest = type;

        if (!remove_text(rest, keyword) || !remove_text(rest, " ")) {
            return false;
        }

        type = rest;

        return true;
    }

    std::optional<function_declaration> declared_type::split_function(std::string_view type) {
        if (!remove_text(type, spelling::functions::keyword_func) || !remove_text(type, spelling::functions::begin_arguments)) {
            return std::nullopt;
        }

        function_declaration types;
        size_t start = 0;
        size_t depth = 0;

        for (size_t index = 0; index < type.size(); ++index) {
            const auto rest = type.substr(index);
            const bool is_end = rest.starts_with(spelling::functions::end_arguments);
            const bool is_separator = rest.starts_with(spelling::functions::func_argument_separator);

            if (rest.starts_with(spelling::functions::func_return_type)) {
                //the `>` of an arrow does not end generic arguments
                index += spelling::functions::func_return_type.size() - 1;
            } else if (rest.starts_with(spelling::functions::begin_arguments) || rest.starts_with(spelling::generics::generic_begin)) {
                ++depth;
            } else if (depth > 0) {
                depth -= is_end || rest.starts_with(spelling::generics::generic_end) ? 1 : 0;
            } else if (is_separator || is_end) {
                if (index > start) {
                    types.parameter_types.emplace_back(type.substr(start, index - start));
                }

                if (is_separator) {
                    //a space follows each separator
                    start = index + spelling::functions::func_argument_separator.size() + 1;
                    continue;
                }

                type.remove_prefix(index + spelling::functions::end_arguments.size());

                //brackets after a return type belong to that type
                if (auto result = type; remove_text(result, " ") && remove_modifier(result, spelling::functions::func_return_type)) {
                    types.return_type = result;
                }

                return type.empty() == types.return_type.empty() ? std::optional(types) : std::nullopt;
            }
        }

        return std::nullopt;
    }

    bool declared_type::is_function(std::string_view type) {
        remove_modifier(type, spelling::types::keyword_owning);
        remove_modifier(type, spelling::types::keyword_constant);

        return remove_modifier(type, spelling::types::keyword_reference) && split_function(type);
    }

    declared_value declared_type::describe(std::string_view type) {
        if (is_function(type)) {
            return {.name = type, .is_function = true};
        }

        std::optional<std::string_view> length;

        //the first brackets belong to the outer array, and the last ones of generic arguments are in front of a `>`
        while (type.ends_with(spelling::types::array_index_end)) {
            const auto start = type.rfind(spelling::types::array_index_begin);

            if (start == std::string_view::npos) {
                break;
            }

            length = type.substr(start + 1, type.size() - start - 2);
            type = type.substr(0, start);
        }

        if (length) {
            return {.name = type, .is_reference = length->empty(), .is_fixed_array = !length->empty()};
        }

        remove_modifier(type, spelling::types::keyword_owning);
        remove_modifier(type, spelling::types::keyword_constant);

        if (remove_modifier(type, spelling::types::keyword_reference)) {
            return {.name = type, .is_reference = true};
        }

        const bool is_pointer = remove_modifier(type, spelling::types::keyword_pointer);

        return {.name = type, .is_pointer = is_pointer};
    }

    std::string_view declared_type::get_innermost_name(std::string_view type) {
        while (true) {
            if (remove_modifier(type, spelling::types::keyword_owning) || remove_modifier(type, spelling::types::keyword_constant) || remove_modifier(type, spelling::types::keyword_reference) || remove_modifier(type, spelling::types::keyword_pointer)) {
                continue;
            }

            //the brackets of a return type do not belong to the function type
            if (split_function(type)) {
                return type;
            }

            if (const auto start = type.rfind(spelling::types::array_index_begin); type.ends_with(spelling::types::array_index_end) && start != std::string_view::npos) {
                type = type.substr(0, start);
            } else if (type.starts_with(spelling::groups::begin_group) && type.ends_with(spelling::groups::end_group)) {
                type = type.substr(1, type.size() - 2);
            } else {
                return type;
            }
        }
    }
} // shade
