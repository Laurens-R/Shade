//
// Created by Laurens Ruijtenberg on 24/12/2026.
//

#ifndef SHADE_CALL_SLOT_SIZES_HPP
#define SHADE_CALL_SLOT_SIZES_HPP

#include <cstdint>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/function_signature.hpp>

#include "../machine/c_call_slot_sizes.hpp"
#include "program_lowering_context.hpp"

namespace shade {
    /// How much of the stack the calls of a function need next to its own slots. All calls of the same kind share one place, so each size is that of the largest call.
    struct call_slot_sizes {
        private:
            /// A call of a function of Shade.
            void add_call(const program_lowering_context &program, const function_signature &signature);

        public:
            uint32_t host_calls = 0;
            uint32_t memory_arguments = 0;
            uint32_t simd_arguments = 0;
            c_call_slot_sizes c_calls{};

            [[nodiscard]] static call_slot_sizes create(const program_lowering_context &program, const bytecode_function &function);

            /// All of them together, with their alignment.
            [[nodiscard]] uint32_t get_total() const;
    };
} // shade

#endif //SHADE_CALL_SLOT_SIZES_HPP
