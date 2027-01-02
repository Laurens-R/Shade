//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_HOST_TYPE_DESCRIPTION_HPP
#define SHADE_HOST_TYPE_DESCRIPTION_HPP

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string_view>
#include <typeindex>
#include <vector>

#include <shared/spelling.hpp>

namespace shade {
    /// One `[...]` after a type.
    struct host_array_part {
        /// Only for a fixed array.
        size_t length = 0;
        bool is_dynamic = false;
        /// Only for a dynamic array.
        bool is_owned = false;

        bool operator==(const host_array_part &) const = default;
    };

    /// A type of C++ in a declaration. The path of a struct or enum in Shade is only known by the `runtime`. See /docs/runtime/external-functions.md#registering.
    struct host_type_description {
        /// The name in Shade of a `string`.
        static constexpr std::string_view string_name = spelling::types::keyword_string;

        /// The name in Shade of a number, `bool`, `char` or `string`. Empty for a struct, enum or function.
        std::string_view name{};
        /// Only for a struct or enum.
        std::optional<std::type_index> type{};
        /// Whether the value itself is constant, also behind a reference. For an array, whether the array as a whole is.
        bool is_const = false;
        /// Only for an array: whether its elements refer to something constant, but can be replaced.
        bool has_constant_elements = false;
        /// Whether it is a function value, or an array of them. It always has `is_ref`.
        bool is_function = false;
        /// Only for a function.
        std::vector<host_type_description> function_parameters{};
        /// Only for a function: one type, or none if it returns nothing.
        std::vector<host_type_description> function_results{};
        /// These belong to the innermost elements of an array.
        bool is_owned = false;
        bool is_ref = false;
        /// The number of `ptr`.
        size_t pointer_count = 0;
        /// The outer array first.
        std::vector<host_array_part> parts{};
        /// Whether it is a `shade::value`, which releases a struct or fixed array.
        bool is_released = false;

        /// Whether the value itself is passed, and not only an address.
        [[nodiscard]] bool is_value() const {
            return !is_ref && pointer_count == 0 && std::ranges::none_of(parts, &host_array_part::is_dynamic);
        }

        /// Whether it is a function value itself, which refers to nothing that has a `const` of its own.
        [[nodiscard]] bool is_function_value() const {
            return is_function && parts.empty();
        }

        /// What is passed to and returned by a function.
        [[nodiscard]] std::vector<host_type_description> get_passed_types() const {
            auto types = function_parameters;
            types.append_range(function_results);

            return types;
        }

        /// The type as a parameter or result. The caller has a copy of its own, so it does not notice whether that of the function is constant.
        [[nodiscard]] host_type_description get_as_passed() const {
            auto passed = *this;
            passed.is_const = is_const && !is_value() && !is_function_value();

            return passed;
        }

        /// Whether it is a `string` itself, which releases its own text.
        [[nodiscard]] bool is_string() const {
            return has_strings() && parts.empty();
        }

        /// Whether it is a `string`, or a fixed array of them.
        [[nodiscard]] bool has_strings() const {
            return is_value() && name == string_name;
        }

        bool operator==(const host_type_description &) const = default;
    };
} // shade

#endif //SHADE_HOST_TYPE_DESCRIPTION_HPP
