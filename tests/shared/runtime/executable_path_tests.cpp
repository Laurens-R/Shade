//
// Created by Laurens Ruijtenberg on 26/12/2026.
//

#include <filesystem>

#include <gtest/gtest.h>

#include <shared/runtime/executable_path.hpp>

TEST(executable_path, is_the_program_with_the_tests) {
    const auto path = shade::executable_path::get();
    EXPECT_TRUE(path.is_absolute());
    EXPECT_EQ(path, std::filesystem::canonical(path));
    EXPECT_TRUE(std::filesystem::is_regular_file(path));
    EXPECT_EQ(path.stem(), "tests");
    EXPECT_EQ(path.parent_path(), std::filesystem::canonical(SHADE_TEST_COMMAND_FOLDER));
}
