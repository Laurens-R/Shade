//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include "../../thread_stack.hpp"

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <shared/limits.hpp>

namespace shade {
    uintptr_t thread_stack::get_end() {
        ULONG_PTR lowest = 0;
        ULONG_PTR highest = 0;
        GetCurrentThreadStackLimits(&lowest, &highest);

        return lowest;
    }

    void thread_stack::prepare(const uintptr_t lowest_address) {
        const volatile char local = 0;

        //Windows only makes the next page usable when the page before it is used, so none can be skipped
        for (auto address = reinterpret_cast<uintptr_t>(&local); address > lowest_address + limits::smallest_page_size;) {
            address -= limits::smallest_page_size;
            (void) *reinterpret_cast<const volatile char *>(address);
        }

        (void) *reinterpret_cast<const volatile char *>(lowest_address);
    }
} // shade
