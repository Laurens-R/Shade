//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_HOST_CALL_LOWERING_HPP
#define SHADE_HOST_CALL_LOWERING_HPP

#include <cstdint>

#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/instruction.hpp>

#include "lowering_context.hpp"

namespace shade {
    /// A call through memory. See /docs/compiler/code-generation/external-functions.md#calling-a-host-function.
    class host_call_lowering {
        public:
            /// How many bytes the arguments and the result of a call take.
            [[nodiscard]] static uint32_t get_slot_size(const bytecode_program &program, const instruction &instruction);
            /// Must be called once for each function, before its instructions. All host calls of the function share the place, with the size of the largest one. Nothing is made for a size of 0.
            static void create_place(lowering_context &context, uint32_t size);
            static void lower(lowering_context &context, const instruction &instruction);
    };
} // shade

#endif //SHADE_HOST_CALL_LOWERING_HPP
