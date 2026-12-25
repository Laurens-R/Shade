//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_HOST_VALUE_CALLS_HPP
#define SHADE_HOST_VALUE_CALLS_HPP

#include <cstdint>

namespace shade {
    /// The functions of the runtime that generated code calls for a function value of the host. Both are a `host_call` with the `runtime` as the context, and the address of the `host_function_object` as the first argument. See /docs/runtime/external-functions.md#creating-a-function.
    class host_value_calls {
        public:
            /// Calls the callable. The other arguments are those of a function of the host with the same types.
            static bool call(void *context, const uint64_t *arguments, uint64_t *result);

            /// Destroys the callable. The generated code gives back the memory.
            static bool release(void *context, const uint64_t *arguments, uint64_t *result);
    };
} // shade

#endif //SHADE_HOST_VALUE_CALLS_HPP
