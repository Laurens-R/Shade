//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "error_texts.hpp"

#include <utility>

namespace shade {
    std::string_view error_texts::get_text(const execution_error_kind kind) {
        switch (kind) {
            case execution_error_kind::null_value: return "A value that is null is used.";
            case execution_error_kind::index_out_of_bounds: return "The index is out of bounds.";
            case execution_error_kind::division_by_zero: return "An integer is divided by zero.";
            case execution_error_kind::calls_too_deep: return "There is no room left for another call.";
            case execution_error_kind::external_function_failed: return "A function of the host failed.";
            case execution_error_kind::negative_size: return "The size of an array is negative.";
            case execution_error_kind::different_number_of_elements: return "The arrays do not have the same number of elements.";
            case execution_error_kind::no_enum_name: return "No name of the enum has this value.";
            case execution_error_kind::no_memory_left: return "There is no memory left.";
            case execution_error_kind::target_released: return "The object that contains the target was released during the assignment.";
            case execution_error_kind::text_part_out_of_bounds: return "The text does not have this part.";
            case execution_error_kind::variable_without_value: return "A module variable is used before it has a value.";
        }

        std::unreachable();
    }
} // shade
