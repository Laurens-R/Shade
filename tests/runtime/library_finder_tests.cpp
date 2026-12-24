//
// Created by Laurens Ruijtenberg on 23/12/2026.
//

#include <cstdint>
#include <filesystem>
#include <fstream>
#include <string>

#include <gtest/gtest.h>

#include <runtime/libraries/library_finder.hpp>
#include <shared/platform.hpp>

#include "../c_library/test_library.h"

using shade::library_finder;

TEST(library_finder, library_in_a_folder) {
    library_finder finder;
    finder.add_folder(std::filesystem::temp_directory_path());
    finder.add_folder(SHADE_TEST_LIBRARY_FOLDER);

    const auto &library = finder.find("shade_test_library");
    ASSERT_TRUE(library.has_value()) << library.error();
    EXPECT_EQ(library->find_function("return_i8"), reinterpret_cast<uint64_t>(&return_i8));
    EXPECT_EQ(library->find_function("function_that_does_not_exist"), 0);
    EXPECT_EQ(&finder.find("shade_test_library"), &library);
}

TEST(library_finder, library_of_the_system) {
    library_finder finder;
    //the same functions have another library on each platform
    const std::string name = shade::current_platform == shade::platform::windows ? "ucrtbase" : "libm";

    const auto &library = finder.find(name);
    ASSERT_TRUE(library.has_value()) << library.error();
    EXPECT_NE(library->find_function("cos"), 0);
}

TEST(library_finder, library_that_does_not_exist) {
    library_finder finder;
    EXPECT_FALSE(finder.find("library_that_does_not_exist").has_value());
}

TEST(library_finder, file_that_is_not_a_library) {
    const auto folder = std::filesystem::temp_directory_path() / "shade_library_finder";
    std::filesystem::create_directory(folder);
    std::ofstream(folder / ("shade_test_library" + std::string(shade::get_properties(shade::current_platform).library_extension))) << "text";

    //the correct library in the next folder is not used
    library_finder finder;
    finder.add_folder(folder);
    finder.add_folder(SHADE_TEST_LIBRARY_FOLDER);
    EXPECT_FALSE(finder.find("shade_test_library").has_value());

    std::filesystem::remove_all(folder);
}
