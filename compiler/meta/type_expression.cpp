//
// Created by Laurens Ruijtenberg on 19/12/2026.
//

#include "type_expression.hpp"

#include <algorithm>
#include <limits>
#include <optional>
#include <ranges>

#include "../exceptions.hpp"
#include "type_definition.hpp"

namespace shade {
    /// The size of an array with the given parts. Empty if it does not fit in a size_t.
    static std::optional<size_t> calculate_array_size(const std::vector<array_part> &array_parts, const size_t element_size) {
        size_t size = element_size;

        //the last part is the innermost array
        for (const auto &part : array_parts | std::views::reverse) {
            if (part.is_dynamic) {
                size = address_with_length_size;
                continue;
            }

            if (size != 0 && part.size > std::numeric_limits<size_t>::max() / size) return std::nullopt;
            size *= part.size;
        }

        return size;
    }

    bool type_expression::has_dynamic_array_part() const {
        return std::ranges::any_of(array_parts, &array_part::is_dynamic);
    }

    bool type_expression::has_valid_array_size() const {
        if (is_void()) throw compiler_exception("has_valid_array_size: the type expression has no type.");

        return calculate_array_size(array_parts, is_function() ? address_with_length_size : type->get_size()).has_value();
    }

    size_t type_expression::get_size() const {
        if (is_void()) throw compiler_exception("get_size: the type expression has no type.");

        if (is_ptr) return address_size;
        if (is_ref || is_function()) return address_with_length_size;

        //the size of the type is only needed if its values are stored in place. Otherwise a struct that refers to itself would never end.
        const auto size = calculate_array_size(array_parts, has_dynamic_array_part() ? 0 : type->get_size());
        if (!size) throw compiler_exception("get_size: the array is too large.");
        return *size;
    }

    size_t type_expression::get_alignment() const {
        if (is_void()) throw compiler_exception("get_alignment: the type expression has no type.");

        return is_stored_by_address() ? address_size : type->get_alignment();
    }
} // shade
