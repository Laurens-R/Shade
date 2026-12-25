//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_EXECUTION_ERROR_HPP
#define SHADE_EXECUTION_ERROR_HPP

#include <cstddef>
#include <cstdint>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/runtime_error_kind.hpp>

namespace shade {
    /// All runtime errors that generated code can cause. The texts belong to the runtime.
    enum class execution_error_kind : uint32_t {
        null_value,
        index_out_of_bounds,
        division_by_zero,
        calls_too_deep,
        /// The runtime knows the reason.
        external_function_failed,
        negative_size,
        different_number_of_elements,
        no_enum_name,
        variable_without_value,
        no_memory_left,
        target_released,
        text_part_out_of_bounds
    };

    constexpr execution_error_kind get_execution_error(const runtime_error_kind kind) {
        return static_cast<execution_error_kind>(static_cast<uint32_t>(execution_error_kind::negative_size) + static_cast<uint32_t>(kind));
    }

    static_assert(get_execution_error(static_cast<runtime_error_kind>(runtime_error_kind_count - 1)) == execution_error_kind::text_part_out_of_bounds, "The errors of the bytecode must be the last ones, in the same order.");

    struct execution_error {
        execution_error_kind kind{};
        /// Line 0 if the source has no place for it.
        bytecode_position position;

        bool operator==(const execution_error &) const = default;
    };
} // shade

#endif //SHADE_EXECUTION_ERROR_HPP
