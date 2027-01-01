//
// Created by Laurens Ruijtenberg on 01/01/2027.
//

#include "simd_function_table.hpp"

#include <algorithm>
#include <array>

#include "../compiler_exception.hpp"
#include "../lang/spelling.hpp"

#include "simd_elements.hpp"

namespace shade {
    namespace {
        constexpr auto functions = std::to_array<simd_function_description>({
            {.function = simd_function::abs, .keyword = spelling::functions::keyword_simd_abs, .smallest_value_count = 1, .largest_value_count = 1, .elements = simd_elements::with_absolute_value, .needs_type = false, .can_use_arrays = true},
            {.function = simd_function::all, .keyword = spelling::functions::keyword_simd_all, .smallest_value_count = 1, .largest_value_count = 1, .elements = simd_elements::unsigned_integers, .needs_type = false, .can_use_arrays = false},
            {.function = simd_function::any, .keyword = spelling::functions::keyword_simd_any, .smallest_value_count = 1, .largest_value_count = 1, .elements = simd_elements::unsigned_integers, .needs_type = false, .can_use_arrays = false},
            {.function = simd_function::cast, .keyword = spelling::functions::keyword_simd_cast, .smallest_value_count = 1, .largest_value_count = 1, .elements = simd_elements::all, .needs_type = true, .can_use_arrays = true},
            {.function = simd_function::ceil, .keyword = spelling::functions::keyword_simd_ceil, .smallest_value_count = 1, .largest_value_count = 1, .elements = simd_elements::floating_point, .needs_type = false, .can_use_arrays = true},
            {.function = simd_function::floor, .keyword = spelling::functions::keyword_simd_floor, .smallest_value_count = 1, .largest_value_count = 1, .elements = simd_elements::floating_point, .needs_type = false, .can_use_arrays = true},
            {.function = simd_function::load, .keyword = spelling::functions::keyword_simd_load, .smallest_value_count = 2, .largest_value_count = 2, .elements = simd_elements::all, .needs_type = true, .can_use_arrays = false},
            {.function = simd_function::max, .keyword = spelling::functions::keyword_simd_max, .smallest_value_count = 2, .largest_value_count = 2, .elements = simd_elements::all_except_64_bit_integers, .needs_type = false, .can_use_arrays = true},
            {.function = simd_function::min, .keyword = spelling::functions::keyword_simd_min, .smallest_value_count = 2, .largest_value_count = 2, .elements = simd_elements::all_except_64_bit_integers, .needs_type = false, .can_use_arrays = true},
            {.function = simd_function::round, .keyword = spelling::functions::keyword_simd_round, .smallest_value_count = 1, .largest_value_count = 1, .elements = simd_elements::floating_point, .needs_type = false, .can_use_arrays = true},
            {.function = simd_function::select, .keyword = spelling::functions::keyword_simd_select, .smallest_value_count = 3, .largest_value_count = 3, .elements = simd_elements::all, .needs_type = false, .can_use_arrays = true},
            {.function = simd_function::shuffle, .keyword = spelling::functions::keyword_simd_shuffle, .smallest_value_count = 2, .largest_value_count = 3, .elements = simd_elements::all, .needs_type = false, .can_use_arrays = true},
            {.function = simd_function::sqrt, .keyword = spelling::functions::keyword_simd_sqrt, .smallest_value_count = 1, .largest_value_count = 1, .elements = simd_elements::floating_point, .needs_type = false, .can_use_arrays = true},
            {.function = simd_function::store, .keyword = spelling::functions::keyword_simd_store, .smallest_value_count = 3, .largest_value_count = 3, .elements = simd_elements::all, .needs_type = false, .can_use_arrays = false},
            {.function = simd_function::sum, .keyword = spelling::functions::keyword_simd_sum, .smallest_value_count = 1, .largest_value_count = 1, .elements = simd_elements::all, .needs_type = false, .can_use_arrays = false},
            {.function = simd_function::trunc, .keyword = spelling::functions::keyword_simd_trunc, .smallest_value_count = 1, .largest_value_count = 1, .elements = simd_elements::floating_point, .needs_type = false, .can_use_arrays = true}
        });
    }

    const simd_function_description *simd_function_table::find(const std::string_view keyword) {
        const auto *const found = std::ranges::find(functions, keyword, &simd_function_description::keyword);
        return found == functions.end() ? nullptr : found;
    }

    const simd_function_description &simd_function_table::get(const simd_function function) {
        const auto *const found = std::ranges::find(functions, function, &simd_function_description::function);

        if (found == functions.end()) {
            throw compiler_exception("simd_function_table: this function does not exist.");
        }

        return *found;
    }

    std::span<const simd_function_description> simd_function_table::get_functions() {
        return functions;
    }
} // shade
