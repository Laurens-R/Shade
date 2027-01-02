//
// Created by Laurens Ruijtenberg on 02/01/2027.
//

#include <cstddef>
#include <map>
#include <ranges>
#include <vector>

#include <gtest/gtest.h>

#include <compiler/backend/targets/native/lowering/memory_parts.hpp>
#include <shared/limits.hpp>

using shade::memory_part;
using shade::memory_parts;

namespace {
    std::vector<memory_part> get_list(const memory_parts &parts) {
        return {parts.begin(), parts.end()};
    }

    /// Each byte is in a part, and no part is outside the size or larger than possible.
    void expect_complete(const std::vector<memory_part> &parts, const size_t size, const size_t largest_part) {
        size_t end = 0;

        for (const auto &part : parts) {
            EXPECT_LE(part.distance, end) << size;
            EXPECT_GT(part.distance + part.size, end) << size;
            EXPECT_LE(part.size, largest_part) << size;
            end = part.distance + part.size;
        }

        EXPECT_EQ(end, size);
    }
}

TEST(memory_parts, parts_of_a_copy) {
    const std::map<size_t, std::vector<memory_part>> expected = {
        {0, {}},
        {1, {{0, 1}}},
        {3, {{0, 2}, {2, 1}}},
        {7, {{0, 4}, {3, 4}}},
        {8, {{0, 8}}},
        {12, {{0, 8}, {8, 4}}},
        {13, {{0, 8}, {5, 8}}},
        {16, {{0, 16}}},
        {24, {{0, 16}, {16, 8}}},
        {28, {{0, 16}, {12, 16}}},
        {32, {{0, 16}, {16, 16}}}
    };

    for (const auto &[size, parts] : expected) {
        EXPECT_EQ(get_list(memory_parts::create_for_copy(size)), parts) << size;
    }
}

TEST(memory_parts, parts_of_a_clear) {
    EXPECT_EQ(get_list(memory_parts::create_for_clear(16)), (std::vector<memory_part>{{0, 8}, {8, 8}}));
    EXPECT_EQ(get_list(memory_parts::create_for_clear(21)), (std::vector<memory_part>{{0, 8}, {8, 8}, {13, 8}}));
    EXPECT_EQ(get_list(memory_parts::create_for_clear(32)), (std::vector<memory_part>{{0, 8}, {8, 8}, {16, 8}, {24, 8}}));
}

TEST(memory_parts, every_size) {
    for (size_t size = 0; size <= shade::limits::maximum_inline_copy_size; ++size) {
        const auto copied = get_list(memory_parts::create_for_copy(size));
        EXPECT_TRUE(memory_parts::is_possible(size));
        EXPECT_LE(copied.size(), 2) << size;
        expect_complete(copied, size, 16);
        expect_complete(get_list(memory_parts::create_for_clear(size)), size, 8);
    }

    EXPECT_FALSE(memory_parts::is_possible(shade::limits::maximum_inline_copy_size + 1));
}
