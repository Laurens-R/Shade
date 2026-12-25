//
// Created by Laurens Ruijtenberg on 18/09/2026.
//

#ifndef SHADE_TYPE_EXPRESSION_HPP
#define SHADE_TYPE_EXPRESSION_HPP

#include <cstddef>
#include <cstdint>
#include <expected>
#include <memory>
#include <string>
#include <vector>

#include <shared/utils/cstring.hpp>

#include "array_part.hpp"
#include "type_error.hpp"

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

    /// The modifiers of the innermost elements of an array, such as the `ref` in `ref i32[5]`.
    struct element_modifiers {
        bool is_owned = false;
        /// Only used if the array itself is not constant.
        bool is_const = false;
        size_t pointer_count = 0;
        bool is_ref = false;
    };

    /// A type_expression represents every type of type indicator in the language.
    /// No matter if it's related to a function argument, a variable declaration, a struct field
    /// or any other place where a type is defined in one shape or the other.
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
        /// The modifiers of the innermost elements. Only used for an array. See /docs/compiler/parser/type-expressions.md#arrays.
        element_modifiers elements;
        /// These belong to the array as a whole. A dynamic array always has `is_ref`, although that is not written.
        bool is_owned = false;
        bool is_const = false;
        /// The number of times that `ptr` is written: 2 for a `ptr ptr i32`.
        size_t pointer_count = 0;
        bool is_ref = false;
        /// False if something in the expression is wrong, such as its modifiers or an array size. The error has then already been logged.
        /// For a declaration, the type itself can be unknown as well, see `create_unknown`.
        bool is_valid = true;

        /// The type of a declaration in which the type is wrong. It takes no space. The error must have been logged.
        static type_expression create_unknown(size_t token_index_from, size_t token_index_to);

        [[nodiscard]] bool is_void() const {
            return type == nullptr && function == nullptr && !is_ptr();
        }

        [[nodiscard]] bool is_ptr() const {
            return pointer_count > 0;
        }

        /// Whether this is the type of `ptr(...)`: an address without the type of the value that is stored there.
        [[nodiscard]] bool is_raw_address() const {
            return type == nullptr && function == nullptr && is_ptr();
        }

        /// An array of functions is not a function itself.
        [[nodiscard]] bool is_function() const {
            return function != nullptr && array_parts.empty();
        }

        [[nodiscard]] bool is_array() const {
            return !array_parts.empty();
        }

        [[nodiscard]] bool is_dynamic_array() const {
            return is_array() && array_parts.front().is_dynamic;
        }

        /// Whether the innermost elements of an array are addresses: a `ref`, a `ptr` or a function.
        [[nodiscard]] bool has_address_elements() const {
            return is_array() && (elements.is_ref || elements.pointer_count > 0 || function != nullptr);
        }

        /// The type of an array with these elements, which can be arrays themselves. The modifiers of the element stay with it.
        /// An array without an owner that has elements with one is borrowed, see `get_borrowed_type`.
        static type_expression create_array(const std::vector<array_part> &parts, const type_expression &element, bool is_owned, bool is_const);

        /// The type with which an array can be lent to something that does not own it: a dynamic array without any owner. It is constant if something inside the array is owned.
        [[nodiscard]] type_expression get_borrowed_type() const;

        /// Whether something inside the array has the array as its owner: its elements, or the arrays in it.
        [[nodiscard]] bool has_owned_contents() const;

        /// The type as it is written in the source, with the full path of every type in it. Two types are the same if their names are.
        [[nodiscard]] cstring get_name() const;

        /// Whether both are the same type: the answer is always that of comparing the names, but most names are not written for it.
        [[nodiscard]] bool has_same_name(const type_expression &other) const;

        /// The same for `get_underlying_type` of this type.
        [[nodiscard]] bool has_underlying_type(const type_expression &other) const;

        /// The names of several types, separated by `, `.
        static std::string get_names(const std::vector<type_expression> &types);

        /// The type of the value itself, without the reference to it: `const ref point` becomes `point`. A function and a dynamic array are always references, so an array is only borrowed.
        [[nodiscard]] type_expression get_underlying_type() const;

        /// The arguments of a generic struct, also if the type already refers to an instance.
        [[nodiscard]] const std::vector<type_expression> &get_generic_arguments() const;

        /// Replaces generic parameters by the arguments at the same index. An error if the modifiers cannot be combined, or if the number of arguments is wrong.
        [[nodiscard]] std::expected<type_expression, type_error> fill_in_generics(const std::vector<cstring> &parameter_names, const std::vector<type_expression> &arguments) const;

        /// Becomes the type that is the result of filling in generic arguments, or becomes invalid if the result is an error.
        void replace_with(const std::expected<type_expression, type_error> &filled_in_type);

        /// Whether a generic parameter is used anywhere in the type, so that it is only complete after monomorphizing.
        [[nodiscard]] bool has_generic_parameter() const;

        /// The type of `items[i]`. Must only be used for an array.
        [[nodiscard]] type_expression get_element_type() const;

        /// Whether one of the array parts is dynamic, so that the elements are stored somewhere else.
        [[nodiscard]] bool has_dynamic_array_part() const;

        /// Whether the values of `type` are stored somewhere else, so that only one or more addresses are stored in place.
        [[nodiscard]] bool is_stored_by_address() const {
            return is_ref || is_ptr() || is_function() || has_dynamic_array_part() || has_address_elements();
        }

        /// Whether a value of this type is a fixed array, or has one in it, at any depth.
        [[nodiscard]] bool contains_fixed_array() const;

        /// Whether a value of this type is a `string`, or has one in it, at any depth.
        [[nodiscard]] bool contains_string() const;

        /// Whether a value of this type is a value of the other type, or has one in it, at any depth. Ignores whether they are constant.
        [[nodiscard]] bool contains_by_value(const type_expression &other) const;

        /// Whether a value of this type has a value of the struct in it, at any depth. A struct for which that is true for itself would be infinitely large.
        [[nodiscard]] bool contains_by_value(const type_definition &other) const;

        /// Whether the arrays, without `ref` or `ptr`, are smaller than the limit. Also true if the type of the elements is too large itself. Throws if there is no type.
        [[nodiscard]] bool has_valid_array_size() const;

        /// The number of bytes that a value of this type takes, including modifiers and arrays. At most `largest_size`, and 0 if the type is unknown. Throws if there is no type.
        [[nodiscard]] size_t get_size() const;

        /// Whether `get_size` gives the actual size. It does not if the type is too large, or if an error has been logged for the type of a field in it. Throws if there is no type.
        [[nodiscard]] bool has_valid_size() const;

        /// The offset of a value of this type is always a multiple of its alignment, which is at least 1. Throws if there is no type, unless it is unknown.
        [[nodiscard]] size_t get_alignment() const;
    };
} // shade

#endif //SHADE_TYPE_EXPRESSION_HPP
