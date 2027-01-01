//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#ifndef SHADE_CALL_REPLACER_HPP
#define SHADE_CALL_REPLACER_HPP

#include <cstddef>
#include <cstdint>
#include <map>
#include <utility>
#include <vector>

#include <shared/bytecode/bytecode_function.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/instruction.hpp>

#include "call_order.hpp"
#include "code_room.hpp"
#include "remaining_macro_call.hpp"

namespace shade {
    /// Puts the instructions of a function at the place of its call. See /docs/compiler/optimizer.md#1-calls-replaced-by-the-function.
    class call_replacer {
        private:
            bytecode_program &p_program;
            const call_order &p_order;
            /// For each function how often an instruction refers to it, and 1 more if it stays without that.
            std::vector<size_t> p_use_counts;
            /// Without a macro in the program, no function has to be searched for them.
            bool p_has_macros;
            /// One for each file and line, in that order.
            std::map<std::pair<file_number, uint32_t>, remaining_macro_call> p_remaining_macro_calls;

            [[nodiscard]] bool is_macro_call(const instruction &call) const;

            /// Whether the call may be replaced, if it is not one of a macro. The size of the function is not judged if this is its only use, because it is removed afterwards.
            [[nodiscard]] bool can_replace(const instruction &call) const;

            /// Gives the calls of macros in the function that can be replaced, in the order of the code, and remembers the other ones. Takes the room that their code needs, and adds their slots to the size of the stack.
            [[nodiscard]] std::vector<const instruction *> choose_macro_calls(const bytecode_function &function, code_room &room, size_t &stack_size);

        public:
            /// Both must exist as long as this object.
            call_replacer(bytecode_program &program, const call_order &order);

            /// The functions that this one calls must have been optimized already.
            void run(function_number caller, code_room room);

            /// The calls of macros that stayed in all functions so far. A place in the source is only given once.
            [[nodiscard]] std::vector<remaining_macro_call> get_remaining_macro_calls() const;
    };
} // shade

#endif //SHADE_CALL_REPLACER_HPP
