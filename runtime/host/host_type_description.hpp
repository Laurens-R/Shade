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
        /// The name in Shade of a number or `bool`. Empty for a struct or enum.
        std::string_view name{};
        /// Only for a struct or enum.
        std::optional<std::type_index> type{};
        /// Whether the value itself is constant, also behind a reference. For an array, whether the array as a whole is.
        bool is_const = false;
        /// Only for an array: whether its elements refer to something constant, but can be replaced.
        bool has_constant_elements = false;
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

        bool operator==(const host_type_description &) const = default;
    };
} // shade

#endif //SHADE_HOST_TYPE_DESCRIPTION_HPP
