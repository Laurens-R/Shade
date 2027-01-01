//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "simd_rules.hpp"

#include <algorithm>
#include <cstddef>
#include <span>

#include "../compiler_exception.hpp"

#include "simd_elements.hpp"

namespace shade {
    namespace {
        std::span<const primitive_types> get_elements(const ops_and_actions operation) {
            switch (operation) {
                case ops_and_actions::add:
                case ops_and_actions::subtract:
                case ops_and_actions::compare_equal:
                case ops_and_actions::compare_not_equal: return simd_elements::all;
                case ops_and_actions::multiply: return simd_elements::with_multiplication;
                case ops_and_actions::divide: return simd_elements::floating_point;
                case ops_and_actions::negate: return simd_elements::with_sign;
                case ops_and_actions::bitwise_and:
                case ops_and_actions::bitwise_or:
                case ops_and_actions::bitwise_xor:
                case ops_and_actions::bitwise_not: return simd_elements::integers;
                case ops_and_actions::bitwise_left_shift: return simd_elements::with_left_shift;
                case ops_and_actions::bitwise_right_shift: return simd_elements::with_right_shift;
                case ops_and_actions::compare_less:
                case ops_and_actions::compare_less_equal:
                case ops_and_actions::compare_greater:
                case ops_and_actions::compare_greater_equal: return simd_elements::all_except_u64;
                default: return {};
            }
        }

        primitive_types get_unsigned_integer(const size_t size) {
            switch (size) {
                case 1: return primitive_types::u8;
                case 2: return primitive_types::u16;
                case 4: return primitive_types::u32;
                case 8: return primitive_types::u64;
                default: throw compiler_exception("simd_rules: no integer has this size.");
            }
        }
    }

    bool simd_rules::has_operator(const ops_and_actions operation, const primitive_types element) {
        return std::ranges::contains(get_elements(operation), element);
    }

    bool simd_rules::is_calculation(const ops_and_actions operation) {
        return !get_elements(operation).empty();
    }

    bool simd_rules::is_comparison(const ops_and_actions operation) {
        return operation >= ops_and_actions::compare_equal && operation <= ops_and_actions::compare_less_equal;
    }

    simd_type simd_rules::get_mask(const simd_type &type) {
        return {type.get_size(), get_unsigned_integer(type.get_size() / type.get_element_count())};
    }

    bool simd_rules::can_convert(const simd_type &from, const simd_type &target) {
        const auto is_integer = [](const simd_type &type) { return type.get_element() == primitive_types::i32 || type.get_element() == primitive_types::u32; };
        const auto is_floating_point = [](const simd_type &type) { return type.get_element() == primitive_types::f32; };

        return from.get_size() == target.get_size() && ((is_integer(from) && is_floating_point(target)) || (is_floating_point(from) && is_integer(target)));
    }
} // shade
