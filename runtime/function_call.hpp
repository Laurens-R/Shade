//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_FUNCTION_CALL_HPP
#define SHADE_FUNCTION_CALL_HPP

#include <cstdint>
#include <span>

namespace shade {
    class runtime;

    /// A call of the host to a function in Shade. See /docs/runtime/external-functions.md#calling-shade.
    class function_call {
        public:
            /// The runtime of the function. Throws a `runtime_error` or `program_exit` if the program has ended, and a `std::logic_error` if it cannot be called now.
            static runtime &check(uint64_t function_address);

            /// Must only be used after `check`. Throws a `runtime_error` or `program_exit` if the program ends.
            static void run(runtime &owner, uint64_t function_address, std::span<const uint64_t> arguments, std::span<uint64_t> results);
    };
} // shade

#endif //SHADE_FUNCTION_CALL_HPP
