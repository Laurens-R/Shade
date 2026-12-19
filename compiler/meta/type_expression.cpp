//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include "type_expression.hpp"

#include <algorithm>
#include <ranges>

#include "../exceptions.hpp"
#include "type_definition.hpp"

namespace shade {
    /// The size of an array in which every element has the given size.
    static size_t get_array_size(const array_part &part, const size_t element_size) {
        return part.is_dynamic ? address_with_length_size : multiply_size(element_size, part.size);
    }

    bool type_expression::has_dynamic_array_part() const {
        return std::ranges::any_of(array_parts, &array_part::is_dynamic);
    }

    bool type_expression::has_valid_array_size() const {
        if (is_void()) throw compiler_exception("has_valid_array_size: the type expression has no type.");

        size_t size = is_function() ? address_with_length_size : type->get_size();
        if (size >= largest_size) return true;

        //the last part is the innermost array
        return std::ranges::all_of(array_parts | std::views::reverse, [&size](const array_part &part) {
            size = get_array_size(part, size);
            return size < largest_size;
        });
    }

    size_t type_expression::get_size() const {
        if (is_void()) throw compiler_exception("get_size: the type expression has no type.");

        if (is_ptr) return address_size;
        if (is_ref || is_function()) return address_with_length_size;

        //the size of the type is only needed if its values are stored in place. Otherwise a struct that refers to itself would never end.
        size_t size = has_dynamic_array_part() ? 0 : type->get_size();
        for (const auto &part : array_parts | std::views::reverse) size = get_array_size(part, size);
        return size;
    }

    size_t type_expression::get_alignment() const {
        if (is_void()) throw compiler_exception("get_alignment: the type expression has no type.");

        return is_stored_by_address() ? address_size : type->get_alignment();
    }
} // shade
