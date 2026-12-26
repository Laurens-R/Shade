//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_RUNTIME_FUNCTION_TABLE_HPP
#define SHADE_RUNTIME_FUNCTION_TABLE_HPP

#include <array>
#include <cstdint>

#include <shared/bytecode/runtime_function.hpp>

namespace shade {
    /// Where the functions of the runtime are. The backend does not depend on the runtime, so it receives them.
    struct runtime_function_table {
        /// The first argument of each function.
        void *context = nullptr;
        /// With the number of the function as the index.
        std::array<uint64_t, runtime_function_count> addresses{};
    };
} // shade

#endif //SHADE_RUNTIME_FUNCTION_TABLE_HPP
