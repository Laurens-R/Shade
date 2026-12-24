//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../../thread_stack.hpp"

#include <pthread.h>

namespace shade {
    uintptr_t thread_stack::get_end() {
        const auto thread = pthread_self();

        //macOS gives the highest address of the stack
        return reinterpret_cast<uintptr_t>(pthread_get_stackaddr_np(thread)) - pthread_get_stacksize_np(thread);
    }

    void thread_stack::prepare([[maybe_unused]] const uintptr_t lowest_address) {
        //the complete stack can be used from the start
    }
} // shade
