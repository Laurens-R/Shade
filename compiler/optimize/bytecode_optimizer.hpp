//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_BYTECODE_OPTIMIZER_HPP
#define SHADE_BYTECODE_OPTIMIZER_HPP

#include <cstddef>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>

#include "calls/call_order.hpp"
#include "calls/call_replacer.hpp"

namespace shade {
    /// Step 2 of the code generation: makes a program faster without changing what it does. See /docs/compiler/optimizer.md.
    class bytecode_optimizer {
        private:
            bytecode_program &p_program;
            /// The size of all functions together, see `bytecode_size`.
            size_t p_program_size;
            /// Of the function that is optimized now.
            size_t p_function_size = 0;
            const call_order p_call_order;
            call_replacer p_call_replacer;

            explicit bytecode_optimizer(bytecode_program &program);

            /// Must be called after a pass that can make the function larger, if another one follows that needs the room.
            void update_size(const bytecode_function &function);

            /// How many instructions and operands the function can still get.
            [[nodiscard]] size_t get_room() const;

            void optimize_function(function_number number);

        public:
            /// The program must be correct. It is still correct afterwards, and does the same.
            static void optimize(bytecode_program &program);
    };
} // shade

#endif //SHADE_BYTECODE_OPTIMIZER_HPP
