//
// Created by Laurens Ruijtenberg on 18/09/2026.
//

#ifndef SHADE_TYPE_EXPRESSION_HPP
#define SHADE_TYPE_EXPRESSION_HPP
#include <cstddef>
#include <cstdint>

namespace shade {
    struct type_definition;

    /// The size of an address, which is also the size of a `ptr`.
    inline constexpr size_t address_size = sizeof(uint64_t);

    /// The size of a `ref`, a `string` and a dynamic array: an address and a length.
    inline constexpr size_t address_with_length_size = 2 * address_size;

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
        type_definition *type = nullptr;
        size_t token_index_from = 0;
        size_t token_index_to = 0;
        uint64_t fixed_array_size = 0;
        bool is_owned = false;
        bool is_const = false;
        bool is_array = false;
        bool is_ptr = false;
        bool is_ref = false;
        bool is_dynamic_array = false;
        /// False if the type was found, but its modifiers or array size are wrong. The error has then already been logged.
        bool is_valid = true;

        [[nodiscard]] bool is_void() const {
            return type == nullptr;
        }

        /// Whether a value of this type is stored somewhere else, so that only its address is stored in place.
        [[nodiscard]] bool is_stored_by_address() const {
            return is_ref || is_ptr || is_dynamic_array;
        }

        /// The number of bytes that a value of this type takes, including modifiers and arrays. Throws if there is no type.
        [[nodiscard]] size_t get_size() const;

        /// The offset of a value of this type is always a multiple of its alignment, which is at least 1. Throws if there is no type.
        [[nodiscard]] size_t get_alignment() const;
    };
}

#endif //SHADE_TYPE_EXPRESSION_HPP
