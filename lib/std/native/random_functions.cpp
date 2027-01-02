//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include "random_functions.hpp"

#include <cstdint>
#include <random>

#include <runtime/runtime.hpp>

namespace shade {
    namespace {
        /// Throws if the system has no random numbers.
        uint64_t get_system_number() {
            static_assert(std::random_device::min() == 0 && std::random_device::max() == UINT32_MAX);
            thread_local std::random_device device;
            const uint64_t high = device();

            return high << 32 | device();
        }
    }

    void random_functions::add(runtime &runtime) {
        runtime.add_optional_function<&get_system_number>("std::random::get_system_number");
    }
} // shade
