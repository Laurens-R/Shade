//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#ifndef SHADE_HOST_FUNCTION_OBJECT_HPP
#define SHADE_HOST_FUNCTION_OBJECT_HPP

#include <cstddef>
#include <cstdint>

#include <shared/limits.hpp>

namespace shade {
    class runtime;

    /// The start of the object of a function value that the host has made. The callable of C++ is directly after it, in the same block. See /docs/runtime/external-functions.md#creating-a-function.
    struct host_function_object {
        /// Calls the callable with the values in memory, in the same way as a `host_call`. It can throw.
        using call_function = void (*)(runtime &owner, void *callable, const uint64_t *arguments, uint64_t *result);
        /// Runs the destructor of the callable. It does not give back the memory.
        using destroy_function = void (*)(void *callable);

        /// Every object with an owner in Shade starts with it.
        uint64_t release_address = 0;
        call_function call = nullptr;
        destroy_function destroy = nullptr;
        /// The other objects that still exist, see `host_function_object_list`.
        host_function_object *previous = nullptr;
        host_function_object *next = nullptr;

        [[nodiscard]] void *get_callable() {
            return this + 1;
        }
    };

    static_assert(offsetof(host_function_object, release_address) == 0, "Shade reads the release address at the start of the object.");
    static_assert(sizeof(host_function_object) % limits::maximum_external_alignment == 0, "The callable after it must be aligned.");
} // shade

#endif //SHADE_HOST_FUNCTION_OBJECT_HPP
