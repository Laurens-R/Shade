//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_EXTERNAL_TARGET_HPP
#define SHADE_EXTERNAL_TARGET_HPP

#include <cstdint>
#include <variant>

namespace shade {
    /// Each argument and the result take 64 bits, of which only those of the type count. Returns whether the program must end. No exception can leave the function.
    using host_call = bool (*)(void *context, const uint64_t *arguments, uint64_t *result);

    struct c_target {
        uint64_t address = 0;
    };

    struct host_target {
        host_call call = nullptr;
        void *context = nullptr;
    };

    /// What is called for an external function. See /docs/compiler/code-generation/external-functions.md#in-the-backend.
    using external_target = std::variant<c_target, host_target>;
} // shade

#endif //SHADE_EXTERNAL_TARGET_HPP
