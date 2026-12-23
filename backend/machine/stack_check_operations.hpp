//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_STACK_CHECK_OPERATIONS_HPP
#define SHADE_STACK_CHECK_OPERATIONS_HPP

#include "machine_label.hpp"
#include "stack_check.hpp"

namespace shade {
    struct machine_state;

    /// The instructions in front of a function that check the room on the stack.
    class stack_check_operations {
        public:
            /// Continues at `body` if there is room.
            static void generate(machine_state &state, const stack_check &check, machine_label body);
    };
} // shade

#endif //SHADE_STACK_CHECK_OPERATIONS_HPP
