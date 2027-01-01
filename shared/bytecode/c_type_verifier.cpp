//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "c_type_verifier.hpp"

#include <bit>
#include <format>

#include <shared/limits.hpp>

namespace shade {
    std::optional<std::string> c_type_verifier::find_error(const c_value_type &type) {
        if (!type.is_struct()) {
            return std::nullopt;
        }

        const auto &structure = type.structure;

        if (!std::has_single_bit(structure.alignment) || structure.size % structure.alignment != 0) {
            return "The size of a struct for C must be a multiple of its alignment, which must be a power of two.";
        }

        if (structure.alignment > limits::maximum_external_alignment) {
            return std::format("The alignment of a struct for C can be at most {}.", limits::maximum_external_alignment);
        }

        if (!structure.floating_point_type) {
            return std::nullopt;
        }

        const auto value_type = *structure.floating_point_type;

        if (value_type != c_type::f32 && value_type != c_type::f64) {
            return "The type of the values in a struct for C must be f32 or f64.";
        }

        const size_t value_size = value_type == c_type::f32 ? sizeof(float) : sizeof(double);

        if (structure.size == 0 || structure.size % value_size != 0) {
            return "The size of a struct for C must be a multiple of its floating-point type.";
        }

        return std::nullopt;
    }

    size_t c_type_verifier::get_value_count(const c_value_type &type) {
        return type.is_struct() ? limits::c_struct_value_count : 1;
    }
} // shade
