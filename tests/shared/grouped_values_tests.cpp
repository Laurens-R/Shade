//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <cstdint>
#include <vector>

#include <gtest/gtest.h>

#include <shared/utils/grouped_values.hpp>

namespace {
    std::vector<uint32_t> get_values(const shade::grouped_values &values, const size_t group) {
        const auto group_values = values.get(group);

        return {group_values.begin(), group_values.end()};
    }
}

TEST(grouped_values, values_keep_their_order) {
    shade::grouped_values values(4);
    values.add(2, 7);
    values.add(0, 5);
    values.add(2, 3);
    values.add(3, 1);
    values.add(2, 7);
    values.finish();

    EXPECT_EQ(values.get_group_count(), 4);
    EXPECT_EQ(get_values(values, 0), (std::vector<uint32_t>{5}));
    EXPECT_EQ(get_values(values, 1), (std::vector<uint32_t>{}));
    EXPECT_EQ(get_values(values, 2), (std::vector<uint32_t>{7, 3, 7}));
    EXPECT_EQ(get_values(values, 3), (std::vector<uint32_t>{1}));
}

TEST(grouped_values, without_values) {
    shade::grouped_values values(2);
    values.finish();

    EXPECT_TRUE(values.get(0).empty());
    EXPECT_TRUE(values.get(1).empty());
}
