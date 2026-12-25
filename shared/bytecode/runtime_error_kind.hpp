//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_RUNTIME_ERROR_KIND_HPP
#define SHADE_RUNTIME_ERROR_KIND_HPP

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <utility>

namespace shade {
    /// The runtime errors that the instruction `check` can cause. The other checks each have one error of their own.
    enum class runtime_error_kind : uint32_t {
        negative_size,
        different_number_of_elements,
        no_enum_name,
        variable_without_value,
        no_memory_left,
        target_released,
        text_part_out_of_bounds
    };

    inline constexpr size_t runtime_error_kind_count = static_cast<size_t>(runtime_error_kind::text_part_out_of_bounds) + 1;

    constexpr std::string_view get_name(const runtime_error_kind kind) {
        switch (kind) {
            case runtime_error_kind::negative_size: return "negative_size";
            case runtime_error_kind::different_number_of_elements: return "different_number_of_elements";
            case runtime_error_kind::no_enum_name: return "no_enum_name";
            case runtime_error_kind::variable_without_value: return "variable_without_value";
            case runtime_error_kind::no_memory_left: return "no_memory_left";
            case runtime_error_kind::target_released: return "target_released";
            case runtime_error_kind::text_part_out_of_bounds: return "text_part_out_of_bounds";
        }

        std::unreachable();
    }
} // shade

#endif //SHADE_RUNTIME_ERROR_KIND_HPP
