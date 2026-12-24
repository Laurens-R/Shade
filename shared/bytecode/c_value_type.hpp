//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_C_VALUE_TYPE_HPP
#define SHADE_C_VALUE_TYPE_HPP

#include <cstddef>
#include <optional>

#include "c_type.hpp"

namespace shade {
    /// Everything that C needs to know about a struct to pass or return it, on every platform.
    struct c_struct {
        size_t size = 0;
        size_t alignment = 1;
        /// The type of every value in the struct, if all of them are floating-point numbers of the same type.
        std::optional<c_type> floating_point_type{};

        bool operator==(const c_struct &) const = default;
    };

    /// The type of a parameter, argument or result of a C function. See /docs/compiler/code-generation/external-functions.md#structs-and-addresses.
    struct c_value_type {
        c_type type = c_type::i32;
        /// Only for a `structure`.
        c_struct structure{};

        c_value_type() = default;

        //not explicit, because a type is complete with only its name, except for a struct
        constexpr c_value_type(const c_type type) : type(type) {
        }

        constexpr c_value_type(const c_struct &structure) : type(c_type::structure), structure(structure) {
        }

        [[nodiscard]] constexpr bool is_struct() const {
            return type == c_type::structure;
        }

        bool operator==(const c_value_type &) const = default;
    };
} // shade

#endif //SHADE_C_VALUE_TYPE_HPP
