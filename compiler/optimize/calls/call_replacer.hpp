//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_CALL_REPLACER_HPP
#define SHADE_CALL_REPLACER_HPP

#include <cstddef>
#include <vector>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/instruction.hpp>

#include "call_order.hpp"

namespace shade {
    /// Puts the instructions of a function at the place of its call. See /docs/compiler/optimizer.md#1-calls-replaced-by-the-function.
    class call_replacer {
        private:
            bytecode_program &p_program;
            const call_order &p_order;
            /// For each function how often something refers to it: an instruction, the host or the runtime.
            std::vector<size_t> p_use_counts;

            /// Whether the call may be replaced. The size of the function is not judged if this is its only use, because it is removed afterwards.
            [[nodiscard]] bool can_replace(const instruction &call) const;

        public:
            /// Both must exist as long as this object.
            call_replacer(bytecode_program &program, const call_order &order);

            /// The functions that this one calls must have been optimized already. The room is the number of instructions and operands that the function can still get.
            void run(function_number caller, size_t room);
    };
} // shade

#endif //SHADE_CALL_REPLACER_HPP
