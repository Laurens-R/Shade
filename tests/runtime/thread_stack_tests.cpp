//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstdint>
#include <thread>

#include <gtest/gtest.h>

#include <runtime/thread_stack.hpp>
#include <shared/limits.hpp>

using shade::thread_stack;

namespace {
    uintptr_t get_address(const char &local) {
        return reinterpret_cast<uintptr_t>(&local);
    }
}

TEST(thread_stack, end_is_below_a_local_variable) {
    const char local = 0;

    EXPECT_LT(thread_stack::get_end(), get_address(local));
}

TEST(thread_stack, each_thread_has_its_own) {
    const auto end = thread_stack::get_end();
    uintptr_t other_end = 0;
    uintptr_t other_address = 0;

    std::thread([&] {
        const char local = 0;
        other_end = thread_stack::get_end();
        other_address = get_address(local);
    }).join();

    EXPECT_NE(other_end, end);
    EXPECT_LT(other_end, other_address);
}

TEST(thread_stack, can_be_used_after_it_has_been_prepared) {
    //a new thread has not used its stack yet
    std::thread([] {
        const char local = 0;
        const auto lowest_address = thread_stack::get_end() + shade::limits::guard_stack_size;
        ASSERT_LT(lowest_address, get_address(local));
        thread_stack::prepare(lowest_address);

        const volatile char value = *reinterpret_cast<const volatile char *>(lowest_address);
        (void) value;
    }).join();
}
