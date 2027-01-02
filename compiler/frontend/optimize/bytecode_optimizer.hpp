//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_BYTECODE_OPTIMIZER_HPP
#define SHADE_BYTECODE_OPTIMIZER_HPP

#include <cstddef>
#include <vector>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>

#include "calls/call_order.hpp"
#include "calls/call_replacer.hpp"
#include "calls/code_room.hpp"
#include "calls/remaining_macro_call.hpp"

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

            /// What the current function can still get.
            [[nodiscard]] code_room get_room() const;

            void optimize_function(function_number number);

            /// Pass 2 and 3.
            void optimize_values(bytecode_function &function);

            /// Pass 8, which runs between pass 4 and 5.
            void optimize_loops(bytecode_function &function);

            /// Pass 9, for a function that is otherwise finished.
            void join_rounds(bytecode_function &function);

            /// Pass 6, which also gives what is left of the function new numbers.
            void remove_unused_code(bytecode_function &function) const;

            /// The part of pass 7 after the functions without a use are gone.
            void remove_unused_variables() const;

        public:
            /// The program must be correct. It is still correct afterwards, and does the same. Returns the calls of macros that stayed.
            static std::vector<remaining_macro_call> optimize(bytecode_program &program);
    };
} // shade

#endif //SHADE_BYTECODE_OPTIMIZER_HPP
