//
// Created by Laurens Ruijtenberg on 25/12/2026.
//

#include <filesystem>

#include <gtest/gtest.h>

#include <command/command_folder.hpp>

TEST(command_folder, is_the_folder_of_the_program) {
    const auto folder = shade::command_folder::get();
    EXPECT_TRUE(folder.is_absolute());
    EXPECT_EQ(folder, std::filesystem::canonical(folder));
    //this is the program with the tests
    EXPECT_EQ(folder, std::filesystem::canonical(SHADE_TEST_COMMAND_FOLDER));
}
