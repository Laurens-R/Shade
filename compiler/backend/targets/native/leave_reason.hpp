//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_LEAVE_REASON_HPP
#define SHADE_LEAVE_REASON_HPP

#include <cstdint>

#include <shared/bytecode/runtime_error_kind.hpp>

#include "../../execution_error.hpp"

namespace shade {
    /// The meaning of the two values that generated code gives to `leave`. The machine layer uses 0 as the reason if the code did not leave.
    class leave_reason {
        private:
            static constexpr uint64_t p_first_error = 2;
            /// Added to the reason of an error with the position of a call. It is more than every other reason.
            static constexpr uint64_t p_at_caller = 256;
            static constexpr uint64_t p_last_error = p_first_error + static_cast<uint64_t>(get_execution_error(static_cast<runtime_error_kind>(runtime_error_kind_count - 1)));

            static_assert(p_last_error < p_at_caller, "The reason of an error would look like that of another one.");

        public:
            /// The detail is the exit code.
            static constexpr uint64_t exit = 1;

            /// The detail is the number of the position.
            static constexpr uint64_t get_reason(const execution_error_kind kind) {
                return p_first_error + static_cast<uint64_t>(kind);
            }

            /// The detail is the address to which the function returns. The error has the position of the call.
            static constexpr uint64_t get_reason_at_caller(const execution_error_kind kind) {
                return p_at_caller + get_reason(kind);
            }

            static constexpr bool is_at_caller(const uint64_t reason) {
                return reason >= p_at_caller;
            }

            static constexpr execution_error_kind get_error(const uint64_t reason) {
                return static_cast<execution_error_kind>(reason % p_at_caller - p_first_error);
            }
    };
} // shade

#endif //SHADE_LEAVE_REASON_HPP
