//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

#include <shared/utils/circle_finder.hpp>

using shade::circle_finder;

namespace {
    std::vector<uint32_t> get_order(const circle_finder &circles) {
        const auto order = circles.get_order();

        return {order.begin(), order.end()};
    }

    std::vector<uint32_t> get_numbers_in_circles(const circle_finder &circles) {
        auto numbers = get_order(circles);
        std::erase_if(numbers, [&circles](const uint32_t number) { return !circles.is_in_circle(number); });
        std::ranges::sort(numbers);

        return numbers;
    }
}

TEST(circle_finder, nothing) {
    EXPECT_TRUE(circle_finder({}).get_order().empty());
}

TEST(circle_finder, no_circles) {
    const circle_finder circles(std::vector<std::vector<uint32_t>>{{2, 1}, {3}, {3}, {}});

    EXPECT_EQ(get_order(circles), (std::vector<uint32_t>{3, 2, 1, 0}));
    EXPECT_EQ(get_numbers_in_circles(circles), (std::vector<uint32_t>{}));
    EXPECT_NE(circles.get_group(1), circles.get_group(2));
}

TEST(circle_finder, number_that_leads_to_itself) {
    const circle_finder circles(std::vector<std::vector<uint32_t>>{{1}, {1}});

    EXPECT_EQ(get_order(circles), (std::vector<uint32_t>{1, 0}));
    EXPECT_EQ(get_numbers_in_circles(circles), (std::vector<uint32_t>{1}));
    EXPECT_NE(circles.get_group(0), circles.get_group(1));
}

//0 leads to the circle of 3, 1 and 2, which leads to the circle of 4 and 5
TEST(circle_finder, several_circles) {
    const circle_finder circles(std::vector<std::vector<uint32_t>>{{3}, {2}, {3, 4}, {1}, {5}, {4}});

    EXPECT_EQ(get_order(circles), (std::vector<uint32_t>{4, 5, 1, 2, 3, 0}));
    EXPECT_EQ(get_numbers_in_circles(circles), (std::vector<uint32_t>{1, 2, 3, 4, 5}));
    EXPECT_EQ(circles.get_group(1), circles.get_group(2));
    EXPECT_EQ(circles.get_group(1), circles.get_group(3));
    EXPECT_EQ(circles.get_group(4), circles.get_group(5));
    EXPECT_NE(circles.get_group(1), circles.get_group(4));
    EXPECT_NE(circles.get_group(0), circles.get_group(1));
}

TEST(circle_finder, long_circle) {
    constexpr uint32_t count = 100'000;
    std::vector<std::vector<uint32_t>> next_numbers(count);

    for (uint32_t number = 0; number < count; ++number) {
        next_numbers[number] = {(number + 1) % count};
    }

    const circle_finder circles(next_numbers);
    EXPECT_EQ(get_numbers_in_circles(circles).size(), count);
    EXPECT_EQ(circles.get_group(0), circles.get_group(count - 1));
}
