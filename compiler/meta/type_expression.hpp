//
// Created by Laurens Ruijtenberg on 18/09/2026.
//

#ifndef SHADE_TYPE_EXPRESSION_HPP
#define SHADE_TYPE_EXPRESSION_HPP
#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "array_part.hpp"

namespace shade {
    struct function_type;
    struct type_definition;

    /// The size of an address, which is also the size of a `ptr`.
    inline constexpr size_t address_size = sizeof(uint64_t);

    /// The size of a `ref`, a `string` and a dynamic array: an address and a length.
    inline constexpr size_t address_with_length_size = 2 * address_size;

    /// The limit for every size and offset. A calculation that gives more stops at this value, so it can never overflow.
    inline constexpr size_t largest_size = size_t{1} << 63;

    constexpr size_t add_sizes(const size_t first, const size_t second) {
        return first >= largest_size || second >= largest_size - first ? largest_size : first + second;
    }

    constexpr size_t multiply_size(const size_t size, const size_t count) {
        return size != 0 && count > (largest_size - 1) / size ? largest_size : size * count;
    }

    /// The first offset from the given one on that is a multiple of the alignment.
    constexpr size_t get_aligned_offset(const size_t offset, const size_t alignment) {
        return (offset + alignment - 1) / alignment * alignment;
    }

    /**
     * A type_expression represents every type of type indicator in the language.
     * No matter if it's related to a funtion argument, a variable declaration, a struct field
     * or any other place where a type is defined on one shape or the other.
     */
    struct type_expression {
        /// The type that the name refers to: a placeholder for a generic parameter, and nullptr for the type of a function.
        type_definition *type = nullptr;
        size_t token_index_from = 0;
        size_t token_index_to = 0;
        /// The types between `<` and `>` after the name.
        std::vector<type_expression> generic_arguments;
        /// Only set for the type of a function. It is shared between copies, because it never changes.
        std::shared_ptr<const function_type> function;
        /// In the order in which they are written: `i32[3][4]` is an array of 3 arrays of 4 numbers.
        std::vector<array_part> array_parts;
        bool is_owned = false;
        bool is_const = false;
        bool is_ptr = false;
        bool is_ref = false;
        /// False if the type was found, but something else in the expression is wrong, such as its modifiers or an array size. The error has then already been logged.
        bool is_valid = true;

        [[nodiscard]] bool is_void() const {
            return type == nullptr && !is_function();
        }

        [[nodiscard]] bool is_function() const {
            return function != nullptr;
        }

        /// Whether one of the array parts is dynamic, so that the elements are stored somewhere else.
        [[nodiscard]] bool has_dynamic_array_part() const;

        /// Whether the values of `type` are stored somewhere else, so that only one or more addresses are stored in place.
        [[nodiscard]] bool is_stored_by_address() const {
            return is_ref || is_ptr || is_function() || has_dynamic_array_part();
        }

        /// Whether the arrays, without `ref` or `ptr`, are smaller than the limit. Also true if the type of the elements is too large itself. Throws if there is no type.
        [[nodiscard]] bool has_valid_array_size() const;

        /// The number of bytes that a value of this type takes, including modifiers and arrays. At most `largest_size`. Throws if there is no type.
        [[nodiscard]] size_t get_size() const;

        /// The offset of a value of this type is always a multiple of its alignment, which is at least 1. Throws if there is no type.
        [[nodiscard]] size_t get_alignment() const;
    };
}

#endif //SHADE_TYPE_EXPRESSION_HPP
