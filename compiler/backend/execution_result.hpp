//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_EXECUTION_RESULT_HPP
#define SHADE_EXECUTION_RESULT_HPP

#include <cstdint>

#include "execution_error.hpp"

namespace shade {
    enum class execution_result_kind : uint8_t {
        finished,
        exit,
        runtime_error
    };

    /// How a call of a function ended.
    struct execution_result {
        execution_result_kind kind = execution_result_kind::finished;
        /// Only for `exit`.
        int32_t exit_code = 0;
        /// Only for a runtime error.
        execution_error error;

        bool operator==(const execution_result &) const = default;
    };
} // shade

#endif //SHADE_EXECUTION_RESULT_HPP
