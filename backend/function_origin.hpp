//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_FUNCTION_ORIGIN_HPP
#define SHADE_FUNCTION_ORIGIN_HPP

#include <cstdint>
#include <cstring>

#include <shared/bytecode/bytecode_number.hpp>

namespace shade {
    /// To which program a function in machine code belongs. The 8 bytes in front of the function contain the address of this. See /docs/compiler/code-generation/external-functions.md#word-in-front-of-a-function.
    struct function_origin {
        /// What was given to `machine_code_generator`.
        void *owner = nullptr;
        function_number function{};

        /// The address must be that of a function that `machine_code_generator` has made, and its program must still exist.
        [[nodiscard]] static const function_origin &get(const uint64_t function_address) {
            const function_origin *origin = nullptr;
            //the word is not aligned
            std::memcpy(&origin, reinterpret_cast<const void *>(function_address - sizeof(origin)), sizeof(origin));

            return *origin;
        }
    };
} // shade

#endif //SHADE_FUNCTION_ORIGIN_HPP
