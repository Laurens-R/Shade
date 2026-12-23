//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_LEAVE_REASON_HPP
#define SHADE_LEAVE_REASON_HPP

#include <cstdint>
#include <limits>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>

#include "execution_error.hpp"

namespace shade {
    /// The meaning of the two values that generated code gives to `leave`. The machine layer uses 0 as the reason if the code did not leave.
    class leave_reason {
        private:
            static constexpr uint64_t p_first_error = 2;

        public:
            /// The detail is the exit code.
            static constexpr uint64_t exit = 1;

            /// The detail is the position, or for `calls_too_deep` the address of the code after the call.
            static constexpr uint64_t get_reason(const execution_error_kind kind) {
                return p_first_error + static_cast<uint64_t>(kind);
            }

            static constexpr execution_error_kind get_error(const uint64_t reason) {
                return static_cast<execution_error_kind>(reason - p_first_error);
            }

            static constexpr uint64_t get_detail(const bytecode_position &position) {
                return static_cast<uint64_t>(position.file) << 32 | position.line;
            }

            static constexpr bytecode_position get_position(const uint64_t detail) {
                return {.file = create_number<file_number>(detail >> 32), .line = static_cast<uint32_t>(detail & std::numeric_limits<uint32_t>::max())};
            }
    };
} // shade

#endif //SHADE_LEAVE_REASON_HPP
