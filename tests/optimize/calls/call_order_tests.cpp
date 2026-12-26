//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <cstddef>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/frontend/optimize/calls/call_order.hpp>
#include <shared/bytecode/bytecode_number.hpp>
#include <shared/bytecode/bytecode_program.hpp>
#include <shared/bytecode/function_builder.hpp>

using shade::call_order;
using shade::function_number;

namespace {
    /// Each function calls the ones in its list.
    shade::bytecode_program create_program(const std::vector<std::vector<size_t>> &calls) {
        shade::bytecode_program program = {.functions = std::vector<shade::bytecode_function>(calls.size()), .files = {"main.shade"}};

        for (size_t index = 0; index < calls.size(); ++index) {
            shade::function_builder builder(program, shade::create_number<function_number>(index));
            builder.set_position({.line = 1});

            for (const size_t called : calls[index]) {
                builder.calls.call(shade::create_number<function_number>(called), {});
            }

            builder.block_ends.return_values();
        }

        return program;
    }

    std::vector<size_t> get_order(const call_order &order) {
        std::vector<size_t> functions;

        for (const auto function : order.get_functions()) {
            functions.push_back(shade::get_index(function));
        }

        return functions;
    }

    std::vector<bool> get_circles(const call_order &order, const size_t count) {
        std::vector<bool> circles;

        for (size_t index = 0; index < count; ++index) {
            circles.push_back(order.is_in_circle(shade::create_number<function_number>(index)));
        }

        return circles;
    }
}

TEST(call_order, called_functions_come_first) {
    const call_order order(create_program({{2, 1}, {3}, {3}, {}}));

    EXPECT_EQ(get_order(order), (std::vector<size_t>{3, 2, 1, 0}));
    EXPECT_EQ(get_circles(order, 4), (std::vector<bool>{false, false, false, false}));
}

TEST(call_order, circle_starts_with_the_lowest_number) {
    //0 calls the circle of 3, 1 and 2, which calls 4
    const call_order order(create_program({{3}, {2}, {3, 4}, {1}, {}}));

    EXPECT_EQ(get_order(order), (std::vector<size_t>{4, 1, 2, 3, 0}));
    EXPECT_EQ(get_circles(order, 5), (std::vector<bool>{false, true, true, true, false}));
}

TEST(call_order, function_that_calls_itself) {
    const call_order order(create_program({{1}, {1}}));

    EXPECT_EQ(get_order(order), (std::vector<size_t>{1, 0}));
    EXPECT_EQ(get_circles(order, 2), (std::vector<bool>{false, true}));
}

TEST(call_order, long_chain) {
    constexpr size_t count = 100'000;
    std::vector<std::vector<size_t>> calls(count);

    for (size_t index = 0; index + 1 < count; ++index) {
        calls[index] = {index + 1};
    }

    const auto functions = get_order(call_order(create_program(calls)));
    ASSERT_EQ(functions.size(), count);
    EXPECT_EQ(functions.front(), count - 1);
    EXPECT_EQ(functions.back(), 0);
}
