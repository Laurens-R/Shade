//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <array>
#include <cstdint>
#include <stdexcept>
#include <string_view>

#include <gtest/gtest.h>

#include <runtime/function.hpp>
#include <runtime/host/host_type.hpp>
#include <runtime/host/host_value_calls.hpp>
#include <runtime/runtime.hpp>

#include "counted_token.hpp"
#include "loaded_program.hpp"

using shade::host_type;
using shade::host_value_calls;
using shade::runtime;

namespace {
    using number_function = int32_t(int32_t);

    constexpr std::string_view source = "@preserve func f(ref func(i32) -> i32 f) { }";

    /// The address of the object of a value, which generated code passes as the first argument.
    uint64_t get_object(const shade::function<number_function> function) {
        std::array<uint64_t, 2> places{};
        host_type<shade::function<number_function>>::store(places.data(), function);

        return places[1];
    }
}

TEST(host_value_calls, call) {
    use_program(source, [](runtime &) { }, [](runtime &runtime) {
        const auto function = runtime.create_function<number_function>([](shade::runtime &, const int32_t number) { return number * 2; });
        const std::array<uint64_t, 2> arguments = {get_object(function.borrow()), 21};
        uint64_t result = 0;
        EXPECT_FALSE(host_value_calls::call(&runtime, arguments.data(), &result));
        EXPECT_EQ(static_cast<int32_t>(result), 42);
    });
}

TEST(host_value_calls, exception) {
    runtime runtime;
    ASSERT_EQ(load_program(runtime, source), "");
    ASSERT_EQ(runtime.run(), 0);
    const auto function = runtime.create_function<number_function>([](int32_t) -> int32_t { throw std::runtime_error("It failed."); });
    const std::array<uint64_t, 2> arguments = {get_object(function.borrow()), 21};
    uint64_t result = 0;
    //the generated code ends the program at the place of the call
    EXPECT_TRUE(host_value_calls::call(&runtime, arguments.data(), &result));
}

TEST(host_value_calls, release) {
    token_counts counts;

    {
        runtime runtime;
        ASSERT_EQ(load_program(runtime, source), "");
        ASSERT_EQ(runtime.run(), 0);
        auto function = runtime.create_function<number_function>([token = counted_token(counts)](const int32_t number) { return number; });
        const auto other = runtime.create_function<number_function>([token = counted_token(counts)](const int32_t number) { return number; });
        const uint64_t object = get_object(function.borrow());
        EXPECT_FALSE(host_value_calls::release(&runtime, &object, nullptr));
        EXPECT_EQ(counts.get_alive(), 1);
        //the memory is still there, because the generated code gives it back
        EXPECT_EQ(runtime.get_memory_usage().block_count, 2);
        //the value of C++ must not release it again
        ASSERT_EQ(runtime.end(), 0);
    }

    //it is not on the list any more
    EXPECT_EQ(counts.get_alive(), 0);
    EXPECT_EQ(counts.made, counts.destroyed);
}
