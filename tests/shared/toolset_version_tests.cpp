//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <gtest/gtest.h>

#include <shared/toolset_version.hpp>

using shade::toolset_version;

TEST(toolset_version, text) {
    EXPECT_EQ((toolset_version{.first = 1, .second = 20, .third = 300}).get_text(), "1.20.300");
}

TEST(toolset_version, current_version_comes_from_the_build) {
    EXPECT_NE(shade::current_toolset_version, toolset_version{});
}
