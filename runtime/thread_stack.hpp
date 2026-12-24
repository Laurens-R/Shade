//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#ifndef SHADE_THREAD_STACK_HPP
#define SHADE_THREAD_STACK_HPP

#include <cstdint>

namespace shade {
    /// The stack of the thread that runs now. Each operating system has its own implementation in `platform`. See /docs/runtime/loading-and-running.md#stack.
    class thread_stack {
        public:
            /// The lowest address of the stack.
            static uintptr_t get_end();

            /// Makes the stack usable from the place where it is now down to the address, which must be above the end.
            static void prepare(uintptr_t lowest_address);
    };
} // shade

#endif //SHADE_THREAD_STACK_HPP
